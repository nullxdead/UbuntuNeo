#include "loader.c"
#include "route.h"
#include <IndustryStandard/Acpi65.h>
_Static_assert(sizeof(EFI_ACPI_6_5_GIC_STRUCTURE)==82,"GICC");
_Static_assert(sizeof(EFI_ACPI_6_5_GENERIC_TIMER_DESCRIPTION_TABLE)==104,"GTDT");
static EFI_STATUS EFIAPI output(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *p, CHAR16 *str){return 0;}
static EFI_LOADED_IMAGE_PROTOCOL img;
static EFI_DEVICE_PATH_UTILITIES_PROTOCOL util;
static EFI_DEVICE_PATH_PROTOCOL dp;
static int starts;
static EFI_STATUS result;
static EFI_STATUS EFIAPI handle(EFI_HANDLE h, EFI_GUID *g, VOID **p){
    if(g==&fsGuid)return EFI_NOT_FOUND;
    *p=g==&loaded?(VOID*)&img:(VOID*)&dp;
    return 0;
}
#include "build/firmware.inc"
static EFI_STATUS EFIAPI gettable(UINTN i,EFI_ACPI_SDT_HEADER **t,EFI_ACPI_TABLE_VERSION *v,UINTN *k){
    UINT8 *list[]={tAPIC,tFACP,tGTDT,tDSDT};
    if(i>=4)return EFI_NOT_FOUND;
    *t=(EFI_ACPI_SDT_HEADER *)list[i];
    return EFI_SUCCESS;
}
static EFI_ACPI_SDT_PROTOCOL sdt={.GetAcpiTable=gettable};
static EFI_STATUS EFIAPI locate(EFI_GUID *g,VOID *r,VOID **p){*p=g==&sdtGuid?(VOID*)&sdt:(VOID*)&util;return 0;}
static EFI_DEVICE_PATH_PROTOCOL *EFIAPI append(const EFI_DEVICE_PATH_PROTOCOL *p,const EFI_DEVICE_PATH_PROTOCOL *n){
    return p==&dp && n->Length[0]==sizeof(file) ? &dp : NULL;
}
static EFI_STATUS EFIAPI load(BOOLEAN b,EFI_HANDLE h,EFI_DEVICE_PATH_PROTOCOL *p,VOID *buf,UINTN len,EFI_HANDLE *child){
    *child=&img;
    return result;
}
static EFI_STATUS EFIAPI start(EFI_HANDLE h,UINTN *len,CHAR16 **data){starts++;return EFI_ABORTED;}
static EFI_STATUS EFIAPI release(VOID *p){return 0;}
static int mode, delays;
static EFI_STATUS EFIAPI readkey(EFI_SIMPLE_TEXT_INPUT_PROTOCOL *p, EFI_INPUT_KEY *k){
    if (!mode) return EFI_NOT_READY;
    k->ScanCode=mode==1?SCAN_ESC:0;
    k->UnicodeChar=mode==2?CHAR_CARRIAGE_RETURN:0;
    return 0;
}
static EFI_STATUS EFIAPI stall(UINTN us){delays++;return 0;}
int main(void){
    for(unsigned i=0;i<65536;i++){
        if(neo_spi(0,1,i)!=(i==1092?64:-1) || neo_line(i)!=(i==64?1092:-1))return 1;
    }
    if(neo_spi(1,1,1092)!=-1 || neo_spi(0,4,1092)!=-1)return 2;
    EFI_BOOT_SERVICES b={.HandleProtocol=handle,.LocateProtocol=locate,.LoadImage=load,.StartImage=start,.FreePool=release};
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL out={.OutputString=output};
    EFI_CONFIGURATION_TABLE t={acpi,&dp};
    EFI_SYSTEM_TABLE s={.BootServices=&b,.ConOut=&out,.ConfigurationTable=&t};
    util.AppendDeviceNode=append;
    if(entry(&s,&s)!=EFI_NOT_FOUND)return 3;
    s.NumberOfTableEntries=1;
    if(entry(&s,&s)!=EFI_COMPROMISED_DATA)return 8;
    for(unsigned j=0;j<8;j++){
        tFACP[140+j]=(UINTN)tDSDT>>(8*j);
        tFACP[9]-=tFACP[140+j];
    }
    tAPIC[9]^=1;
    if(entry(&s,&s)!=EFI_CRC_ERROR)return 9;
    tAPIC[9]^=1;
    result=EFI_SECURITY_VIOLATION;
    if(entry(&s,&s)!=result || starts)return 4;
    EFI_SIMPLE_TEXT_INPUT_PROTOCOL in={.ReadKeyStroke=readkey};
    s.ConIn=&in;
    b.Stall=stall;
    mode=1;
    if(entry(&s,&s)!=EFI_ABORTED || starts || delays)return 5;
    mode=0;
    if(entry(&s,&s)!=result || delays!=100 || starts)return 6;
    mode=2;
    result=0;
    return entry(&s,&s)!=EFI_ABORTED || starts!=1;
}
