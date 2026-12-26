#include "ans.h"

static void put(uint8_t *p,uint64_t x,unsigned n){
    while(n--){*p++=(uint8_t)x;x>>=8;}
}
static uint64_t get(const uint8_t *p,unsigned n){
    uint64_t x=0;
    while(n)x=(x<<8)|p[--n];
    return x;
}
/* Single mapped 4 KiB page only. Never construct a write or a PRP list. */
static int prepare(AnsRequest *r,uint8_t op,uint8_t tag,uint32_t nsid,uint64_t dma){
    if(!r || !dma || (dma&4095) || dma>UINT64_MAX-4095 || nsid==UINT32_MAX)
        return ANS_INVALID;
    for(unsigned i=0;i<sizeof *r;i++)((uint8_t*)r)[i]=0;
    r->sqe[0]=op;
    put(r->sqe+2,tag,2);
    put(r->sqe+4,nsid,4);
    put(r->sqe+24,dma,8);
    r->tcb[1]=1; /* DMA from device */
    r->tcb[2]=tag;
    put(r->tcb+24,dma,8);
    return ANS_OK;
}
int ans_identify(AnsRequest *r,uint32_t nsid,uint64_t dma){
    if(prepare(r,6,0,nsid,dma))return ANS_INVALID;
    r->sqe[40]=nsid?0:1;
    return ANS_OK;
}
int ans_parse_namespace(const uint8_t *p,uint32_t len,AnsNamespace *out){
    if(!p || len!=4096 || !out || p[25]>15 || (p[26]&0xf0) || (p[29]&7))return ANS_INVALID;
    unsigned idx=p[26]&15;
    if(idx>p[25])return ANS_INVALID;
    const uint8_t *fmt=p+128+4*idx;
    uint64_t blocks=get(p,8);
    if(!blocks || get(p+8,8)>blocks || get(fmt,2) || (fmt[2]!=9 && fmt[2]!=12))
        return ANS_INVALID;
    out->blocks=blocks;
    out->blockBytes=1U<<fmt[2];
    return ANS_OK;
}
int ans_read(AnsRequest *r,const AnsNamespace *ns,uint32_t nsid,uint8_t tag,
             uint64_t lba,uint32_t count,uint64_t dma,uint32_t capacity){
    if(!ns || !nsid || !tag || tag>=64 || !count || lba>=ns->blocks ||
       count>ns->blocks-lba || (ns->blockBytes!=512 && ns->blockBytes!=4096) ||
       count>4096/ns->blockBytes || capacity<count*ns->blockBytes)return ANS_INVALID;
    if(prepare(r,2,tag,nsid,dma))return ANS_INVALID;
    put(r->sqe+40,lba,8);
    put(r->sqe+48,count-1,2);
    put(r->tcb+4,count-1,2);
    return ANS_OK;
}
int ans_completion(const uint8_t cqe[16],uint16_t queue,uint16_t cid,uint8_t phase,uint16_t *status){
    if(!cqe || !status || phase>1)return ANS_INVALID;
    uint16_t s=get(cqe+14,2);
    if((s&1)!=phase)return ANS_PENDING;
    if(get(cqe+10,2)!=queue || get(cqe+12,2)!=cid)return ANS_OTHER;
    *status=s>>1;
    return *status?ANS_DEVICE_ERROR:ANS_OK;
}
