#include <Uefi.h>
#include <Protocol/AcpiTable.h>
#include <IndustryStandard/Acpi65.h>
#include "build/firmware.inc"
typedef EFI_ACPI_6_5_FIXED_ACPI_DESCRIPTION_TABLE FADT;
_Static_assert(sizeof(tFACP)==sizeof(FADT) && __builtin_offsetof(FADT,XDsdt)==140,"FADT ABI");
_Static_assert(sizeof(tAPIC)==44+6*sizeof(EFI_ACPI_6_5_GIC_STRUCTURE)+24+16,"MADT ABI");
_Static_assert(sizeof(tGTDT)==sizeof(EFI_ACPI_6_5_GENERIC_TIMER_DESCRIPTION_TABLE),"GTDT ABI");

static UINT32 le32(const UINT8 *p) {
    return (UINT32)p[0]|((UINT32)p[1]<<8)|((UINT32)p[2]<<16)|((UINT32)p[3]<<24);
}
static BOOLEAN valid(const UINT8 *p,UINTN n,UINT32 sig) {
    if(n<36 || le32(p)!=sig || le32(p+4)!=n) return FALSE;
    UINT8 sum=0;
    for(UINTN i=0;i<n;i++) sum+=p[i];
    return sum==0;
}
/* Called only by platform DXE on an empty AcpiTableDxe instance after
 * confirming the virtual GIC and PSCI/HVC contract. No automatic dispatch. */
EFI_STATUS EFIAPI WinNeoInstallAcpi(EFI_ACPI_TABLE_PROTOCOL *acpi, UINTN keys[4])
{
    static const struct { UINT8 *p; UINTN len; UINT32 sig; } tables[]={
        {tDSDT,sizeof tDSDT,SIGNATURE_32('D','S','D','T')},
        {tAPIC,sizeof tAPIC,SIGNATURE_32('A','P','I','C')},
        {tGTDT,sizeof tGTDT,SIGNATURE_32('G','T','D','T')},
        {tFACP,sizeof tFACP,SIGNATURE_32('F','A','C','P')}};
    if(!acpi || !keys) return EFI_INVALID_PARAMETER;
    for(UINTN i=0;i<4;i++)
        if(!valid(tables[i].p,tables[i].len,tables[i].sig)) return EFI_COMPROMISED_DATA;
    for(UINTN i=0;i<4;i++){
        EFI_STATUS rc=acpi->InstallAcpiTable(acpi,tables[i].p,tables[i].len,keys+i);
        if(EFI_ERROR(rc)){
            while(i){
                --i;
                if(EFI_ERROR(acpi->UninstallAcpiTable(acpi,keys[i]))) return EFI_ABORTED;
            }
            return rc;
        }
    }
    return EFI_SUCCESS;
}
