#include "topology.h"
/* Firmware-only fallback when EFI_ACPI_SDT_PROTOCOL is not exported.
 * Restrict physical pointers to ACPI descriptors prior to ExitBootServices. */
typedef struct {UINT8 *map;UINTN size,stride;} NeoMap;
static BOOLEAN covered(NeoMap *m,UINT64 p,UINTN len){
    if(!p || !len || m->stride<sizeof(EFI_MEMORY_DESCRIPTOR) ||
       m->size%m->stride || p>MAX_UINT64-len)return FALSE;
    for(UINTN i=0;i<m->size;i+=m->stride){
        EFI_MEMORY_DESCRIPTOR *d=(VOID*)(m->map+i);
        if(d->Type!=EfiACPIReclaimMemory && d->Type!=EfiACPIMemoryNVS)continue;
        if(d->NumberOfPages>(MAX_UINT64-d->PhysicalStart)/4096)continue;
        if(p>=d->PhysicalStart && p+len<=d->PhysicalStart+d->NumberOfPages*4096)return TRUE;
    }
    return FALSE;
}
static UINT64 little(const UINT8 *p,UINTN n){
    UINT64 v=0;
    while(n)v=(v<<8)|p[--n];
    return v;
}
static BOOLEAN checksum(const UINT8 *p,UINTN n){
    UINT8 sum=0;
    while(n--)sum+=*p++;
    return sum==0;
}
static EFI_STATUS inspect(NeoMap *m,const UINT8 *r){
    if(!covered(m,(UINTN)r,36)||little(r,8)!=0x2052545020445352ULL||
       r[15]<2||little(r+20,4)!=36||!checksum(r,20)||!checksum(r,36))
        return EFI_COMPROMISED_DATA;
    const UINT8 *x=(VOID*)(UINTN)little(r+24,8);
    if(!covered(m,(UINTN)x,36)||little(x,4)!=SIGNATURE_32('X','S','D','T'))
        return EFI_COMPROMISED_DATA;
    UINTN len=little(x+4,4);
    if(len<36 || len>36+256*8 || (len-36)%8 || !covered(m,(UINTN)x,len) ||
       !checksum(x,len))return EFI_CRC_ERROR;
    unsigned seen=0;
    for(UINTN i=36;i<len;i+=8){
        const UINT8 *p=(VOID*)(UINTN)little(x+i,8);
        if(!covered(m,(UINTN)p,36))return EFI_COMPROMISED_DATA;
        UINTN flag,min;
        switch(little(p,4)){
        case SIGNATURE_32('A','P','I','C'):flag=1;min=44;break;
        case SIGNATURE_32('G','T','D','T'):flag=2;min=96;break;
        case SIGNATURE_32('F','A','C','P'):flag=4;min=148;break;
        default:continue;
        }
        UINTN n=little(p+4,4);
        if((seen&flag)||n<min||n>0x1000000||!covered(m,(UINTN)p,n))return EFI_COMPROMISED_DATA;
        if(!checksum(p,n))return EFI_CRC_ERROR;
        if(!topology(p,n))return EFI_UNSUPPORTED;
        if(flag==4){
            const UINT8 *d=(VOID*)(UINTN)little(p+140,8);
            if(!covered(m,(UINTN)d,36)||little(d,4)!=SIGNATURE_32('D','S','D','T'))
                return EFI_COMPROMISED_DATA;
            UINTN dl=little(d+4,4);
            if(dl<37||dl>0x1000000||!covered(m,(UINTN)d,dl)||!checksum(d,dl))
                return EFI_COMPROMISED_DATA;
        }
        seen|=flag;
    }
    return seen==7?EFI_SUCCESS:EFI_NOT_FOUND;
}
static EFI_STATUS via_map(EFI_BOOT_SERVICES *b,VOID *r){
    UINTN n=0,k,stride;
    UINT32 v;
    EFI_STATUS rc=b->GetMemoryMap(&n,NULL,&k,&stride,&v);
    for(int attempt=0;attempt<3 && rc==EFI_BUFFER_TOO_SMALL;attempt++){
        if(n>0x1000000)return EFI_BAD_BUFFER_SIZE;
        n+=4096;
        VOID *buf;
        rc=b->AllocatePool(EfiLoaderData,n,&buf);
        if(EFI_ERROR(rc))return rc;
        rc=b->GetMemoryMap(&n,buf,&k,&stride,&v);
        if(!EFI_ERROR(rc)){
            NeoMap map={buf,n,stride};
            rc=inspect(&map,r);
        }
        b->FreePool(buf);
    }
    return rc;
}
