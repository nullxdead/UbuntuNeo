#include <Uefi.h>
#include <Protocol/LoadedImage.h>
#include <Protocol/DevicePathUtilities.h>
#include <Protocol/DevicePath.h>
#include <Guid/Acpi.h>
#include "audit.h"

static EFI_GUID loaded = EFI_LOADED_IMAGE_PROTOCOL_GUID;
static EFI_GUID path = EFI_DEVICE_PATH_PROTOCOL_GUID;
static EFI_GUID utils = EFI_DEVICE_PATH_UTILITIES_PROTOCOL_GUID;
static EFI_GUID acpi = EFI_ACPI_20_TABLE_GUID;
static CHAR16 name[] = L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi";
static struct {
    EFI_DEVICE_PATH_PROTOCOL header;
    CHAR16 text[sizeof(name)/2];
} file = {{MEDIA_DEVICE_PATH, MEDIA_FILEPATH_DP, {sizeof(name)+4,0}},
          L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi"};

#include "trace.h"
#include "xsdt.h"
#include "fdt.h"
static void logcode(EFI_SYSTEM_TABLE *s, CHAR16 *msg, EFI_STATUS code) {
    CHAR16 buf[21]=L"0x0000000000000000\r\n";
    for (int i=17;i>=2;i--,code>>=4) buf[i]=L"0123456789ABCDEF"[code&15];
    record(msg,buf);
    s->ConOut->OutputString(s->ConOut,msg);
    s->ConOut->OutputString(s->ConOut,buf);
}
#include "media_efi.h"
#ifdef WINNEO_RAM
#include "ram.h"
#endif
static EFI_STATUS choose(EFI_SYSTEM_TABLE *s) {
    if (!s->ConIn) return EFI_SUCCESS;
    s->ConOut->OutputString(s->ConOut,
        L"WinNeo ARM64 Boot Manager\r\n"
        L"Enter: Windows PE via Microsoft Boot Manager (default in 5s)\r\n"
        L"Esc: return to firmware\r\n");
    for (UINTN i=0;i<100;i++) {
        EFI_INPUT_KEY key;
        EFI_STATUS rc=s->ConIn->ReadKeyStroke(s->ConIn,&key);
        if (rc==EFI_SUCCESS) {
            if (key.ScanCode==SCAN_ESC) return EFI_ABORTED;
            if (key.UnicodeChar==CHAR_CARRIAGE_RETURN) return EFI_SUCCESS;
        } else if (rc!=EFI_NOT_READY) {
            logcode(s,L"Input unavailable, continuing ",rc);
            break;
        }
        s->BootServices->Stall(50000);
    }
    return EFI_SUCCESS;
}

static EFI_STATUS run(EFI_HANDLE self, EFI_SYSTEM_TABLE *s) {
    EFI_BOOT_SERVICES *b=s->BootServices;
    EFI_LOADED_IMAGE_PROTOCOL *image;
    EFI_DEVICE_PATH_UTILITIES_PROTOCOL *u;
    EFI_DEVICE_PATH_PROTOCOL *dev,*target;
    EFI_HANDLE child;
    EFI_STATUS rc;
    if (!s->ConOut) return EFI_UNSUPPORTED;
    logcode(s,L"WinNeo U00 UEFI revision ",s->Hdr.Revision);
    UINT64 hz;
    asm volatile("mrs %0, cntfrq_el0" : "=r"(hz));
    logcode(s,L"T01 CNTFRQ ",hz);
    rc=probeOnly?EFI_SUCCESS:choose(s);
    if (EFI_ERROR(rc)) return rc;
    for(UINTN f=0;f<s->NumberOfTableEntries;f++){
        UINT8 *p=(UINT8*)&s->ConfigurationTable[f].VendorGuid;
        UINTN j=0;
        while(j<16 && p[j]==((UINT8*)&fdtGuid)[j])j++;
        if(j==16){
            EFI_STATUS dt=check_tree(s->ConfigurationTable[f].VendorTable,16*1024*1024);
            logcode(s,L"F01 J700 AIC3 Device Tree ",dt);
            if(EFI_ERROR(dt))return dt;
        }
    }
    UINTN i;
    for(i=0;i<s->NumberOfTableEntries;i++){
        UINT8 *p=(UINT8*)&s->ConfigurationTable[i].VendorGuid;
        int j=0;
        while(j<16 && p[j]==((UINT8*)&acpi)[j]) j++;
        if(j==16 && s->ConfigurationTable[i].VendorTable) break;
    }
    if(i==s->NumberOfTableEntries){
        logcode(s,L"U01 missing ACPI ",EFI_NOT_FOUND);
        return EFI_NOT_FOUND;
    }
#define STEP(label,call) do {rc=(call); logcode(s,L##label,rc); if(EFI_ERROR(rc)) return rc;} while(0)
    EFI_ACPI_SDT_PROTOCOL *sdt;
    rc=b->LocateProtocol(&sdtGuid,NULL,(VOID**)&sdt);
    if(rc==EFI_NOT_FOUND){
        STEP("U01x XSDT memory map ",via_map(b,s->ConfigurationTable[i].VendorTable));
    } else {
        logcode(s,L"U01a ACPI SDT ",rc);
        if(EFI_ERROR(rc))return rc;
        STEP("U01b MADT GTDT FADT DSDT ",audit(sdt));
    }
    if(probeOnly){logcode(s,L"D01 probe complete ",0);return EFI_SUCCESS;}
    STEP("U02 LoadedImage ",b->HandleProtocol(self,&loaded,(VOID**)&image));
    if(journal)STEP("M05 media ",preflight(s,image->DeviceHandle));
    EFI_HANDLE volume=image->DeviceHandle;
#ifdef WINNEO_RAM
    if(!ramVolume)return EFI_NO_MEDIA;
    volume=ramVolume;
#endif
    STEP("U03 DevicePath ",b->HandleProtocol(volume,&path,(VOID**)&dev));
    STEP("U04 Utilities ",b->LocateProtocol(&utils,NULL,(VOID**)&u));
    target=u->AppendDeviceNode(dev,&file.header);
    if(!target) { logcode(s,L"U05 path ",EFI_OUT_OF_RESOURCES); return EFI_OUT_OF_RESOURCES; }
    rc=b->LoadImage(FALSE,self,target,NULL,0,&child);
    b->FreePool(target);
    logcode(s,L"U06 LoadImage bootmgfw ",rc);
    if(EFI_ERROR(rc)) return rc;
    logcode(s,L"U07 calling StartImage ",0);
    rc=b->StartImage(child,NULL,NULL);
    logcode(s,L"U08 StartImage returned ",rc);
    return rc;
}

EFI_STATUS EFIAPI entry(EFI_HANDLE self, EFI_SYSTEM_TABLE *s){
#ifdef WINNEO_RAM
    return ram_start(self,s);
#else
    probeOnly=FALSE;
    EFI_STATUS rc=open_log(self,s->BootServices);
#ifdef WINNEO_PROBE
    if(EFI_ERROR(rc))return rc;
    probeOnly=TRUE;
#else
    if(EFI_ERROR(rc) && rc!=EFI_NOT_FOUND)return rc;
#endif
    rc=run(self,s);
    finish_log();
    return rc;
#endif
}
