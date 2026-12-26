#include "ans.h"
#include <assert.h>
int main(void){
    uint8_t id[4096]={0},cq[16]={0};
    uint16_t status;
    AnsRequest r;
    AnsNamespace ns;
    assert(!ans_identify(&r,0,0x1000) && r.sqe[40]==1 && r.sqe[0]==6);
    assert(!ans_identify(&r,1,0x1000) && !r.sqe[40]);
    assert(ans_identify(&r,1,0x1001)==ANS_INVALID);
    id[1]=2;id[130]=9;
    assert(!ans_parse_namespace(id,sizeof id,&ns) && ns.blocks==512 && ns.blockBytes==512);
    assert(!ans_read(&r,&ns,1,63,504,8,0x10000001000ULL,4096));
    assert(r.sqe[0]==2 && r.sqe[40]==248 && r.sqe[41]==1 && r.tcb[2]==63);
    assert(r.sqe[48]==7 && r.tcb[4]==7 && r.tcb[29]==1 && r.sqe[29]==1);
    assert(ans_read(&r,&ns,1,1,505,8,4096,4096)==ANS_INVALID);
    assert(ans_read(&r,&ns,1,1,0,9,4096,8192)==ANS_INVALID);
    assert(ans_read(&r,&ns,1,64,0,1,4096,4096)==ANS_INVALID);
    id[130]=12;
    assert(!ans_parse_namespace(id,sizeof id,&ns) && ns.blockBytes==4096);
    assert(ans_read(&r,&ns,1,1,0,1,4096,512)==ANS_INVALID);
    id[128]=1;
    assert(ans_parse_namespace(id,sizeof id,&ns)==ANS_INVALID);
    assert(ans_completion(cq,1,3,1,&status)==ANS_PENDING);
    cq[14]=1;
    assert(ans_completion(cq,1,3,1,&status)==ANS_OTHER);
    cq[10]=1;cq[12]=3;
    assert(!ans_completion(cq,1,3,1,&status));
    cq[14]=5;
    assert(ans_completion(cq,1,3,1,&status)==ANS_DEVICE_ERROR && status==2);

    AnsQueue q;
    ans_init(&q);
    uint8_t tag=0;
    for(int i=1;i<64;i++){
        assert(ans_submit_read(&q,&r,&ns,1,i,1,(uint64_t)i*4096,4096)==ANS_OK);
        assert(r.sqe[2]==i);
    }
    assert(ans_submit_read(&q,&r,&ns,1,0,1,4096,4096)==ANS_PENDING);
    cq[14]=1;
    for(int i=63;i>=1;i--){
        cq[12]=i;
        assert(ans_consume(&q,cq,&tag,&status)==ANS_OK && tag==i);
        assert(ans_consume(&q,cq,&tag,&status)==ANS_OTHER);
    }
    assert(!q.inflight && q.head==63);
    assert(ans_submit_read(&q,&r,&ns,1,0,1,4096,4096)==ANS_PENDING);
    assert(ans_retire(&q,1)==ANS_OK && ans_retire(&q,1)==ANS_INVALID);
    assert(!ans_submit_read(&q,&r,&ns,1,0,1,4096,4096));
    cq[14]=5;
    assert(ans_consume(&q,cq,&tag,&status)==ANS_DEVICE_ERROR);
    assert(!q.head && !q.phase && status==2);
    assert(ans_consume(&q,cq,&tag,&status)==ANS_PENDING);

    AnsReadPlan plan;
    AnsNamespace dev={1ULL<<34,512};
    uint8_t ten[10]={0x28,0,0,0,1,0,0,0,9},sixteen[16]={0x88,0,0,0,0,1,0,0,0,0,0,0,0,1};
    uint64_t start;uint32_t blocks;
    assert(!ans_scsi_read(&plan,&dev,ten,10,4608));
    assert(!ans_next_page(&plan,&start,&blocks)&&start==256&&blocks==8);
    assert(!ans_next_page(&plan,&start,&blocks)&&start==264&&blocks==1);
    assert(ans_next_page(&plan,&start,&blocks)==ANS_INVALID);
    assert(!ans_scsi_read(&plan,&dev,sixteen,16,512)&&plan.lba==(1ULL<<32));
    assert(ans_scsi_read(&plan,&dev,sixteen,16,0)==ANS_INVALID);
    dev.blocks=264;
    assert(ans_scsi_read(&plan,&dev,ten,10,4608)==ANS_INVALID);
    ten[0]=0x2a;
    assert(ans_scsi_read(&plan,&dev,ten,10,4608)==ANS_INVALID);
}
