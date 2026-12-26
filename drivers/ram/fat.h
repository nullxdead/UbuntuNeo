/* Read-only FAT32. Only ASCII path names are required by the ADK boot tree. */
#pragma once
#include <stdint.h>
typedef struct {
    const uint8_t *fat,*data;
    uint32_t cluster_size,count,root;
} WnFat;
typedef struct { uint32_t first,size; uint8_t dir; } WnEntry;
static uint32_t word(const uint8_t *p){return p[0]|(uint32_t)p[1]<<8;}
static uint32_t dword(const uint8_t *p){return word(p)|word(p+2)<<16;}
static int usable(const WnFat *v,uint32_t c){return c>=2 && c-2<v->count;}
static int mount_fat(WnFat *v,const uint8_t *p,uint64_t bytes){
    if(!p||bytes<512||bytes>1073741824||word(p+510)!=0xaa55||
       word(p+11)!=512||dword(p+32)*512ULL!=bytes||word(p+17)||word(p+22))return 0;
    uint32_t unit=p[13],reserved=word(p+14),fat=dword(p+36);
    if(!unit||(unit&(unit-1))||unit>128||!reserved||!fat||p[16]!=2||
       (word(p+40)&128))return 0;
    uint64_t start=reserved+2ULL*fat;
    if(start>=bytes/512)return 0;
    v->count=(bytes/512-start)/unit;
    if(v->count<65525||v->count+2>fat*128ULL)return 0;
    v->cluster_size=unit*512;
    v->fat=p+reserved*512;
    v->data=p+start*512;
    v->root=dword(p+44);
    return usable(v,v->root);
}
static uint32_t next_cluster(const WnFat *v,uint32_t c){
    return usable(v,c)?dword(v->fat+4*c)&0xfffffff:0;
}
static const uint8_t *cluster(const WnFat *v,uint32_t c){
    return v->data+(uint64_t)(c-2)*v->cluster_size;
}
static int fold(int c){return c>='a'&&c<='z'?c-32:c;}
static int equal_name(const char *s,const uint16_t *n,unsigned len){
    for(unsigned i=0;i<len;i++)if(!s[i]||fold(s[i])!=fold(n[i]))return 0;
    return !s[len];
}
static int lookup(const WnFat *v,uint32_t dir,const uint16_t *n,unsigned len,WnEntry *entry){
    if(!len||len>255)return 0;
    char longname[261],shortname[13];
    unsigned expected=0,sum=0,valid=0;
    for(unsigned step=0;step<v->count&&step<4096&&usable(v,dir);step++,dir=next_cluster(v,dir)){
        const uint8_t *p=cluster(v,dir);
        for(unsigned off=0;off<v->cluster_size;off+=32,p+=32){
            if(!p[0])return 0;
            if(p[0]==0xe5){valid=0;continue;}
            if(p[11]==15){
                unsigned seq=p[0]&63;
                if(!seq||seq>20||p[0]&128){valid=0;continue;}
                if(p[0]&64){expected=seq;sum=p[13];valid=1;longname[seq*13]=0;}
                if(!valid||seq!=expected||sum!=p[13]){valid=0;continue;}
                --expected;
                for(unsigned j=0;j<13;j++){
                    unsigned c=word(p+(j<5?1+j*2:j<11?14+(j-5)*2:28+(j-11)*2));
                    if(c>=128&&c!=65535)valid=0;
                    longname[expected*13+j]=c==65535?0:(char)c;
                }
                continue;
            }
            unsigned match=0;
            if(valid&&!expected){
                unsigned s=0;
                for(unsigned j=0;j<11;j++)s=(((s&1)<<7)+(s>>1)+p[j])&255;
                match=s==sum&&equal_name(longname,n,len);
            }
            valid=0;
            if(p[11]&8||p[0]=='.')continue;
            unsigned k=0;
            for(unsigned j=0;j<11;j++)if(p[j]!=' '){
                if(j==8)shortname[k++]='.';
                shortname[k++]=p[j];
            }
            shortname[k]=0;
            if(!match && (len>12 || !equal_name(shortname,n,len)))continue;
            entry->first=word(p+20)<<16|word(p+26);
            entry->size=dword(p+28);entry->dir=!!(p[11]&16);
            return usable(v,entry->first)||(!entry->dir&&!entry->size);
        }
    }
    return 0;
}
static int fat_open(const WnFat *v,WnEntry base,const uint16_t *path,WnEntry *out){
    if(*path=='\\')base=(WnEntry){v->root,0,1};
    for(unsigned level=0;level<32;level++){
        while(*path=='\\')path++;
        if(!*path){*out=base;return 1;}
        unsigned n=0;
        while(path[n]&&path[n]!='\\')if(++n>255)return 0;
        if(!base.dir||!lookup(v,base.first,path,n,&base))return 0;
        path+=n;
    }
    return 0;
}
typedef struct {uint32_t current,index;} WnCursor;
static int fat_read(const WnFat *v,WnEntry e,WnCursor *cache,uint32_t pos,uint8_t *dst,uint32_t n){
    if(e.dir||pos>e.size||n>e.size-pos||e.size>(uint64_t)v->count*v->cluster_size)return 0;
    uint32_t target=pos/v->cluster_size;
    if(!cache->current||target<cache->index){cache->current=e.first;cache->index=0;}
    while(n){
        while(cache->index<target){
            cache->current=next_cluster(v,cache->current);cache->index++;
        }
        if(!usable(v,cache->current))return 0;
        uint32_t off=pos%v->cluster_size,take=v->cluster_size-off;
        if(take>n)take=n;
        const uint8_t *src=cluster(v,cache->current)+off;
        for(uint32_t i=0;i<take;i++)dst[i]=src[i];
        n-=take;dst+=take;pos+=take;target++;
    }
    return 1;
}
