#pragma once
/* Shared by the SDT and XSDT paths. Validate the J700 firmware contract
 * without touching a GIC or pretending a physical AIC is a distributor. */
static UINT64 topo_num(const UINT8 *p,UINTN n){
    UINT64 v=0;
    while(n)v=(v<<8)|p[--n];
    return v;
}
static BOOLEAN topology(const UINT8 *p,UINTN n){
    if(n<36)return FALSE;
    switch(topo_num(p,4)){
    case SIGNATURE_32('G','T','D','T'):{
        if(n<96)return FALSE;
        UINT64 phys=topo_num(p+56,4),virt=topo_num(p+64,4);
        return phys>=16 && phys<32 && virt>=16 && virt<32 && phys!=virt;
    }
    case SIGNATURE_32('F','A','C','P'):
        return n>=148 && (topo_num(p+112,4)&(1U<<20)) && (p[129]&1);
    case SIGNATURE_32('A','P','I','C'):break;
    default:return TRUE;
    }
    UINT64 dist=0,rd=0,span=0;
    unsigned cpus=0;
    UINT32 uids[6];
    for(UINTN i=44;i<n;){
        if(n-i<2 || p[i+1]<2 || p[i+1]>n-i)return FALSE;
        const UINT8 *q=p+i;
        if(q[0]==11){
            if(q[1]<76)return FALSE;
            if(topo_num(q+12,4)&1){
                UINT64 mpidr=topo_num(q+68,8);
                unsigned idx=mpidr<4?(unsigned)mpidr:mpidr==0x10100?4:mpidr==0x10101?5:6;
                if(idx==6 || (cpus&(1U<<idx)))return FALSE;
                UINT32 uid=topo_num(q+8,4);
                for(unsigned j=0;j<6;j++)if((cpus&(1U<<j))&&uids[j]==uid)return FALSE;
                uids[idx]=uid;cpus|=1U<<idx;
            }
        }else if(q[0]==12){
            if(q[1]<24||dist||q[20]!=3)return FALSE;
            dist=topo_num(q+8,8);
            if(!dist || (dist&65535) || dist>MAX_UINT64-65536)return FALSE;
        }else if(q[0]==14){
            if(q[1]<16||rd)return FALSE;
            rd=topo_num(q+4,8);span=topo_num(q+12,4);
            if(!rd||(rd&65535)||span<6*0x20000||rd>MAX_UINT64-span)return FALSE;
        }
        i+=q[1];
    }
    if(!dist||!rd||cpus!=63 || (dist<rd+span&&rd<dist+65536))return FALSE;
    const UINT64 aic=0x301000000ULL,limit=aic+0x1cc000;
    if((dist<limit&&aic<dist+65536)||(rd<limit&&aic<rd+span))return FALSE;
    return TRUE;
}
