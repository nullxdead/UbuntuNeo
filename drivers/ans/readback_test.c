#include "readback.h"
#include <assert.h>
#include <string.h>
static int starts,reads,fail;
static int init(void){starts++;return fail!=1;}
static int identify(uint32_t ns,void *p){
    assert(ns==1);memset(p,0,4096);uint8_t *b=p;
    b[1]=1;b[9]=1;b[130]=fail==3?9:12;return fail!=2;
}
static int read_page(uint32_t n,uint64_t lba,void *p){
    assert(n==1&&lba==1);reads++;
    uint8_t *b=p;memset(b,0,4096);memcpy(b,"EFI PART",8);
    b[12]=92;b[24]=1;b[32]=255;
    uint32_t crc=wn_crc(b,92);memcpy(b+16,&crc,4);
    if(fail==5&&reads==2)b[21]=1;
    if(fail==6)b[16]^=1;
    return fail!=4;
}
int main(void){
    static _Alignas(4096) uint8_t a[4096],b[4096];
    struct wn_ans_hw hw={{0x38dcc0000ULL,0x60000},{0x3cdcc0000ULL,0x10000},{0x38dc50000ULL,0xc000},1039,3,1};
    struct wn_transport t={init,identify,read_page};
    assert(wn_start_j700(&hw,&t,a,b)==WN_RANGE&&!starts);
    hw.nvmmu.base++;
    assert(wn_start_j700(&hw,&t,a,b)==WN_MAP&&!starts);
    hw.nvmmu.base--;hw.nvme.size++;
    assert(wn_start_j700(&hw,&t,a,b)==WN_MAP&&!starts);
    assert(wn_test_read(&t,a,a)==WN_BUFFER&&!starts);
    const int expected[]={WN_OK,WN_INIT,WN_IDENTIFY,WN_FORMAT,WN_READ,WN_COMPARE,WN_GPT};
    for(fail=0;fail<7;fail++){reads=0;assert(wn_test_read(&t,a,b)==expected[fail]);}
}
