#include "topology.h"
#include <Protocol/AcpiSystemDescriptionTable.h>
static EFI_GUID sdtGuid=EFI_ACPI_SDT_PROTOCOL_GUID;

/* Trusted firmware protocol. Compare X_DSDT to the SDT entry without
 * dereferencing any address embedded in AML or in a configuration table. */
static EFI_STATUS audit(EFI_ACPI_SDT_PROTOCOL *sdt)
{
    UINT32 seen=0;
    UINT64 dsdt=0,xdsdt=0;
    for(UINTN i=0;i<256;i++){
        EFI_ACPI_SDT_HEADER *h=NULL;
        EFI_ACPI_TABLE_VERSION v;
        UINTN k;
        EFI_STATUS rc=sdt->GetAcpiTable(i,&h,&v,&k);
        if(rc==EFI_NOT_FOUND)
            return seen!=15 ? EFI_NOT_FOUND :
                (dsdt==xdsdt ? EFI_SUCCESS : EFI_COMPROMISED_DATA);
        if(EFI_ERROR(rc))return rc;
        if(!h)return EFI_COMPROMISED_DATA;
        UINT32 flag,min;
        switch(h->Signature){
        case SIGNATURE_32('A','P','I','C'):flag=1;min=44;break;
        case SIGNATURE_32('G','T','D','T'):flag=2;min=96;break;
        case SIGNATURE_32('D','S','D','T'):flag=4;min=37;dsdt=(UINTN)h;break;
        case SIGNATURE_32('F','A','C','P'):flag=8;min=148;break;
        default:continue;
        }
        if((seen&flag)||h->Length<min||h->Length>0x1000000)return EFI_COMPROMISED_DATA;
        const UINT8 *p=(const UINT8 *)h;
        UINT8 sum=0;
        for(UINT32 j=0;j<h->Length;j++)sum+=p[j];
        if(sum)return EFI_CRC_ERROR;
        if(!topology(p,h->Length))return EFI_UNSUPPORTED;
        if(flag==8)
            for(unsigned j=0;j<8;j++)xdsdt|=(UINT64)p[140+j]<<(8*j);
        seen|=flag;
    }
    return EFI_ABORTED;
}
