#include "aic3.h"

static bool neo_prop(int node,const char *key,u32 bytes,u64 expected)
{
    u32 len=0;
    const void *p=adt_getprop(adt,node,key,&len);
    u64 value=0;
    if (!p || len!=bytes || len>sizeof(value)) return false;
    memcpy(&value,p,len);
    return value==expected;
}

/* One guarded load only. Do not consume the result if exception.c skipped it. */
static bool neo_cap(u32 offset,u32 *out)
{
    if ((offset!=4 && offset!=12) || exc_guard!=GUARD_OFF) return false;
    u64 addr=0x301000000UL+offset;
    int before=exc_count;
    u32 value;
    exc_guard=GUARD_SKIP;
    asm volatile("ldr %w0, [%1]" : "=r"(value) : "r"(addr) : "memory");
    exc_guard=GUARD_OFF;
    if (before!=exc_count) return false;
    *out=value;
    return true;
}

#include "j700_ans.h"
static int neo_ans_map(struct wn_ans_hw *hw)
{
    int p[8]={0},q[8]={0};
    int n=adt_path_offset_trace(adt,"/arm-io/ans",p);
    int m=adt_path_offset_trace(adt,"/arm-io/sart-ans",q);
    if(n<0 || m<0 || !adt_get_property(adt,n,"nvme-secure-bar") ||
       !neo_prop(m,"sart-version",4,3)) return -1;
    u32 len=0;
    const u32 *irq=adt_getprop(adt,n,"interrupts",&len);
    if(!irq || len!=20)return -1;
    u64 a,b,c,d,e,f;
    if(adt_get_reg(adt,p,"reg",3,&a,&b) || adt_get_reg(adt,p,"reg",9,&c,&d) ||
       adt_get_reg(adt,q,"reg",0,&e,&f))return -1;
    *hw=(struct wn_ans_hw){{a,b},{c,d},{e,f},irq[4],3,1};
    printf("WANS reg3=%lx+%lx reg9=%lx+%lx sart=%lx+%lx irq=%u lsq=%d\n",a,b,c,d,e,f,irq[4],wn_ans_lsq(hw));
    return wn_ans_j700(hw)?0:-1;
}
static int neo_j700(void)
{
    int path[8]={0};
    int n=adt_path_offset_trace(adt,"/arm-io/aic",path);
    u64 addr=0,size=0;
    if (chip_id!=T8140 || !adt_is_compatible(adt,0,"J700AP") || n<0 ||
        !adt_is_compatible(adt,n,"aic,3") ||
        adt_get_reg(adt,path,"reg",0,&addr,&size) ||
        addr!=0x301000000UL || size!=0x1cc000 ||
        !neo_prop(n,"aic-iack-offset",8,0x40000) ||
        !neo_prop(n,"cap0-offset",4,4) || !neo_prop(n,"maxnumirq-offset",4,12) ||
        !neo_prop(n,"extint-baseaddress",4,0x10000) ||
        !neo_prop(n,"extintrcfg-stride",4,0x4a00) ||
        !neo_prop(n,"intmaskset-stride",4,0x4a00) ||
        !neo_prop(n,"intmaskclear-stride",4,0x4a00)) return 10;
    printf("WN10 AIC3 base=%lx size=%lx\n",addr,size);
    struct wn_ans_hw ans;
    if(neo_ans_map(&ans))printf("WANS map mismatch, storage disabled\n");
    u64 phys=cur_boot_args.phys_base, bytes=cur_boot_args.mem_size;
    u64 mm=mrs(ID_AA64MMFR0_EL1),pfr=mrs(ID_AA64PFR0_EL1);
    printf("WN11 RAM=%lx bytes=%lx MMFR0=%lx PFR0=%lx MPIDR=%lx\n",
           phys,bytes,mm,pfr,mrs(MPIDR_EL1));
    if (!neo_memory(phys,bytes) || (mm&15)<3 || (mm&15)>6) return 11;
    if (!in_el2()) return 16;
    unsigned gic=(pfr>>24)&15;
    if ((gic==1 || gic==3) && exc_guard==GUARD_OFF) {
        int before=exc_count;
        u64 vtr;
        exc_guard=GUARD_SKIP;
        asm volatile("mrs %0, ICH_VTR_EL2" : "=r"(vtr) :: "memory");
        exc_guard=GUARD_OFF;
        if (before==exc_count)
            printf("WGIC VTR=%lx LRs=%u PRIbits=%u\n",vtr,(unsigned)(vtr&31)+1,(unsigned)((vtr>>29)&7)+1);
        else printf("WGIC VTR trapped\n");
    } else printf("WGIC skipped GIC=%u\n",gic);
    u64 freq=mrs(CNTFRQ_EL0), first=mrs(CNTPCT_EL0);
    for (unsigned i=0;i<1024;i++) asm volatile("nop");
    asm volatile("isb" ::: "memory");
    u64 ticks=mrs(CNTPCT_EL0)-first;
    printf("WN12 CNTFRQ=%lu delta=%lu EL=%lu\n",freq,ticks,mrs(CurrentEL)>>2);
    if (freq!=24000000 || !ticks || ticks>=freq) return 12;
    u32 cap,max;
    if (!neo_cap(4,&cap) || !neo_cap(12,&max)) return 13;
    printf("WN13 CAP0=%x MAXNUMIRQ=%x\n",cap,max);
    struct neo_layout l;
    if (neo_decode(cap,max,&l)) return 14;
    printf("WN14 lines=%u max=%u mask_set=%x mask_clear=%x\n",
           l.count,l.limit,l.mask_set,l.mask_clear);
    return 0;
}
