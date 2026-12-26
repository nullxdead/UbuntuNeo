#pragma once
#include <stdint.h>
#include "j700_ans.h"
/* This entry point is for exclusive firmware ownership before ExitBootServices.
 * A timeout pins both pages. The caller must not recycle DMA memory on failure. */
enum wn_result { WN_OK,WN_MAP,WN_RANGE,WN_BUFFER,WN_INIT,WN_IDENTIFY,WN_FORMAT,WN_READ,WN_COMPARE,WN_GPT };
struct wn_transport {
    int (*start)(void);
    int (*identify)(uint32_t,void *);
    int (*read)(uint32_t,uint64_t,void *);
};
static inline uint64_t wn_num(const uint8_t *p,unsigned n){
    uint64_t v=0;
    while(n)v=v*256+p[--n];
    return v;
}
static inline uint32_t wn_crc(const uint8_t *p,unsigned n){
    uint32_t crc=~0u;
    for(unsigned i=0;i<n;i++){
        crc^=i>=16&&i<20?0:p[i];
        for(unsigned j=0;j<8;j++)crc=(crc>>1)^((0u-(crc&1))&0xedb88320u);
    }
    return ~crc;
}
static inline int wn_test_read(const struct wn_transport *t,uint8_t *a,uint8_t *b){
    if(!t||!t->start||!t->identify||!t->read||!a||!b||a==b||
        (((uintptr_t)a|(uintptr_t)b)&4095))return WN_BUFFER;
    if(!t->start())return WN_INIT;
    if(!t->identify(1,a))return WN_IDENTIFY;
    unsigned fmt=a[26]&15;
    const uint8_t *lbaf=a+128+4*fmt;
    uint64_t blocks=wn_num(a,8);
    if(a[25]>15||fmt>a[25]||(a[26]&0xf0)||(a[29]&7)||wn_num(lbaf,2)||
        lbaf[2]!=12||blocks<6||wn_num(a+8,8)>blocks)return WN_FORMAT;
    for(unsigned i=0;i<4096;i++){a[i]=0x55;b[i]=0xaa;}
    if(!t->read(1,1,a)||!t->read(1,1,b))return WN_READ;
    for(unsigned i=0;i<4096;i++)if(a[i]!=b[i])return WN_COMPARE;
    unsigned size=wn_num(a+12,4);
    if(wn_num(a,8)!=0x5452415020494645ULL||size<92||size>4096||
       wn_num(a+24,8)!=1||wn_num(a+32,8)!=blocks-1||wn_num(a+16,4)!=wn_crc(a,size))
        return WN_GPT;
    return WN_OK;
}
static inline int wn_start_j700(const struct wn_ans_hw *hw,const struct wn_transport *t,
                               uint8_t *a,uint8_t *b){
    if(!wn_ans_j700(hw))return WN_MAP;
    if(!wn_ans_lsq(hw))return WN_RANGE;
    return wn_test_read(t,a,b);
}
