#include <assert.h>
#include "aic3.h"
int main(void){
    struct neo_layout layout;
    struct neo_irq q={0};
    unsigned off=0,bit=0,event=65536+1092;
    assert(!neo_decode(3500,4096,&layout));
    for(unsigned v=0;v<65536;v++){
        if(v!=1)assert(neo_event(&q,&layout,(v<<16)|1092)==-1);
    }
    assert(neo_event(&q,&layout,event)==64);
    assert(neo_ack(&q,0,128,255)==1023 && neo_ack(&q,1,128,128)==1023);
    assert(neo_ack(&q,1,128,129)==64);
    assert(neo_event(&q,&layout,event)==64 && neo_ack(&q,1,128,255)==1023);
    assert(neo_deactivate(&q,&layout,63,&off,&bit)==-1);
    assert(!neo_deactivate(&q,&layout,64,&off,&bit)&&!off&&!bit);
    assert(neo_ack(&q,1,128,255)==64);
    assert(neo_deactivate(&q,&layout,64,&off,&bit)==1);
    assert(off==layout.mask_clear+136 && bit==16);
    assert(neo_deactivate(&q,&layout,64,&off,&bit)==-1);
}
