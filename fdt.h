/* Read only the J700 bindings in the trusted EFI configuration FDT.
 * No register access. Require the identity-mapped /soc used by Asahi. */
static UINT32 be32(const UINT8 *p){
    return ((UINT32)p[0]<<24)|((UINT32)p[1]<<16)|(p[2]<<8)|p[3];
}
static BOOLEAN token(const UINT8 *p,UINTN len,const char *word){
    while(len && *word && *p==(UINT8)*word){len--;p++;word++;}
    return len && !*word && !*p;
}
static EFI_STATUS check_tree(const UINT8 *f,UINTN limit){
    if(!f||limit<40||be32(f)!=0xd00dfeed)return EFI_COMPROMISED_DATA;
    UINTN size=be32(f+4),pos=be32(f+8),str=be32(f+12),names=be32(f+32),bytes=be32(f+36);
    if(size>limit||size<40||pos<40||str<40||str>size||pos>size||
       bytes>size-pos||names>size-str||be32(f+20)<17)return EFI_COMPROMISED_DATA;
    UINTN end=pos+bytes,depth=0;
    BOOLEAN board=FALSE,soc=FALSE,identity=FALSE,aic=FALSE,regs=FALSE,found=FALSE;
    while(pos+4<=end){
        UINT32 t=be32(f+pos);pos+=4;
        if(t==1){
            if(++depth>64)return EFI_COMPROMISED_DATA;
            if(depth==2){soc=token(f+pos,end-pos,"soc");identity=FALSE;}
            if(depth==3){aic=FALSE;regs=FALSE;}
            while(pos<end && f[pos])pos++;
            if(pos==end)return EFI_COMPROMISED_DATA;
            pos=(pos+4)&~(UINTN)3;
        }else if(t==2){
            if(!depth)return EFI_COMPROMISED_DATA;
            if(depth==3 && soc && identity && aic && regs)found=TRUE;
            depth--;
        }else if(t==3){
            if(!depth||pos+8>end)return EFI_COMPROMISED_DATA;
            UINTN n=be32(f+pos),idx=be32(f+pos+4);pos+=8;
            if(idx>=names||n>end-pos)return EFI_COMPROMISED_DATA;
            const UINT8 *key=f+str+idx,*p=f+pos;
            if(token(key,names-idx,"compatible")){
                if(depth==1)board=token(p,n,"apple,j700");
                if(depth==3)aic=token(p,n,"apple,t8140-aic3");
            }
            if(depth==2 && token(key,names-idx,"ranges"))identity=n==0;
            if(depth==3 && token(key,names-idx,"reg") && n==32)
                regs=be32(p)==3 && be32(p+4)==0x1000000 && !be32(p+8) &&
                     be32(p+12)==0x1cc000 && be32(p+16)==3 &&
                     be32(p+20)==0x1040000 && !be32(p+24) && be32(p+28)==0x4000;
            pos=(pos+n+3)&~(UINTN)3;
        }else if(t==9 && !depth)return board&&found?EFI_SUCCESS:EFI_UNSUPPORTED;
        else if(t!=4)return EFI_COMPROMISED_DATA;
    }
    return EFI_COMPROMISED_DATA;
}
