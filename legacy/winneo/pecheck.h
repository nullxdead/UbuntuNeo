#pragma once
/* Bounded reader for a single-image ADK WinPE WIM. No decompression here.
 * This is a structural preflight. Firmware LoadImage remains authoritative. */
typedef unsigned long long WnOffset;
typedef int (*WnRead)(void *,WnOffset,void *,unsigned);
static WnOffset wn_le(const unsigned char *p,unsigned n){
    WnOffset v=0;
    while(n)v=(v<<8)|p[--n];
    return v;
}
static int wn_text(const unsigned char *data,unsigned n,const char *text){
    for(unsigned i=0;i<n;i+=2){
        unsigned j=0;
        while(text[j] && i+2*j+1<n && data[i+2*j]==text[j] && !data[i+2*j+1])j++;
        if(!text[j])return 1;
    }
    return 0;
}
enum { WN_WIM, WN_SDI, WN_BCD, WN_EFI };
static int wn_check(unsigned kind, WnRead read,void *file,unsigned char *buf,unsigned cap){
    if(cap<512 || !read(file,0,buf,512))return 0;
    if(kind==WN_SDI)return wn_le(buf,8)==0x3130303049445324ULL;
    if(kind==WN_BCD)return wn_le(buf,4)==0x66676572 && wn_le(buf+4,4)==wn_le(buf+8,4);
    if(kind==WN_EFI){
        WnOffset off=wn_le(buf+60,4);
        if(wn_le(buf,2)!=0x5a4d || off<64 || off>65536 || !read(file,off,buf,96))return 0;
        return wn_le(buf,6)==0xaa6400004550ULL && wn_le(buf+24,2)==0x20b && wn_le(buf+92,2)==10;
    }
    if(kind!=WN_WIM || wn_le(buf,8)!=0x4d4957534dULL || wn_le(buf+8,4)!=208 ||
       wn_le(buf+40,4)!=0x10001 || wn_le(buf+44,4)!=1 || wn_le(buf+120,4)!=1)return 0;
    WnOffset n=wn_le(buf+72,7),off=wn_le(buf+80,8);
    if(off<208 || off>0xffffffffULL || n<64 || n>cap || (n&1) ||
       n!=wn_le(buf+88,8) || !read(file,off,buf,(unsigned)n))return 0;
    return wn_text(buf,n,"<ARCH>12</ARCH>") &&
           wn_text(buf,n,"<INSTALLATIONTYPE>WindowsPE</INSTALLATIONTYPE>");
}
