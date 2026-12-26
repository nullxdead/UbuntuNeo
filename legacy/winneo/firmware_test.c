#include "firmware.c"
#include "aic3.h"
static UINTN fail,installed;
static EFI_STATUS EFIAPI put(EFI_ACPI_TABLE_PROTOCOL *a, VOID *p, UINTN n, UINTN *key){
    if(installed==fail)return EFI_OUT_OF_RESOURCES;
    *key=++installed;
    return 0;
}
static EFI_STATUS EFIAPI undo(EFI_ACPI_TABLE_PROTOCOL *a,UINTN k){
    if(k!=installed)return EFI_INVALID_PARAMETER;
    --installed;
    return 0;
}
int main(void){
    struct neo_layout l;
    if(neo_decode(1200,4096,&l) || l.mask_set!=0x14400 || l.mask_clear!=0x14600)return 1;
    unsigned off,bit;
    if(neo_mask_plan(&l,64,1,&off,&bit)||off!=0x14488||bit!=(1U<<4))return 8;
    if(neo_mask_plan(&l,64,0,&off,&bit)||off!=0x14688||bit!=(1U<<4))return 9;
    if(!neo_mask_plan(&l,63,0,&off,&bit))return 10;
    if(!neo_decode(1092,4096,&l)||!neo_decode(4097,4096,&l)||!neo_decode(1200,4095,&l))return 2;
    if(!neo_memory(1ULL<<40,8ULL<<30)||neo_memory(1ULL<<40,~0ULL)||neo_memory(0,1))return 3;
    if(le32(tGTDT+56)!=17||le32(tGTDT+64)!=18||le32(tFACP+112)!=(1<<20))return 4;
    UINT32 ids[]={0,1,2,3,0x10100,0x10101};
    for(UINTN i=0;i<6;i++){
        UINT8 *p=tAPIC+44+i*82;
        if(p[0]!=11||p[1]!=82||le32(p+8)!=i||le32(p+68)!=ids[i])return 5;
    }
    EFI_ACPI_TABLE_PROTOCOL a={put,undo};
    UINTN keys[4];
    for(fail=0;fail<4;fail++)
        if(WinNeoInstallAcpi(&a,keys)!=EFI_OUT_OF_RESOURCES||installed)return 6;
    UINT8 *data[]={tFACP,tGTDT,tAPIC,tDSDT};
    for(int i=0;i<4;i++){
        data[i][9]^=1;
        if(WinNeoInstallAcpi(&a,keys)!=EFI_COMPROMISED_DATA||installed)return 7;
        data[i][9]^=1;
    }
    return WinNeoInstallAcpi(&a,keys)!=0||installed!=4;
}
