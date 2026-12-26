#include <Protocol/RamDisk.h>
#include <Protocol/BlockIo.h>
static EFI_GUID ramGuid=EFI_RAM_DISK_PROTOCOL_GUID
static EFI_GUID diskType=EFI_VIRTUAL_DISK_GUID;
static EFI_GUID blockGuid=EFI_BLOCK_IO_PROTOCOL_GUID;
static EFI_HANDLE ramVolume;
static EFI_STATUS run(EFI_HANDLE,EFI_SYSTEM_TABLE *);

#ifdef WINNEO_SPLIT
#include "compact.h"
#endif
/* Parse the loaded PE, whose RVAs are no longer file offsets. */
static EFI_STATUS payload(EFI_LOADED_IMAGE_PROTOCOL *image,UINT8 **out,UINTN *length){
    UINT8 *p=image->ImageBase;
    UINT64 n=image->ImageSize;
    if(!p || n<512 || little(p,2)!=0x5a4d)return EFI_LOAD_ERROR;
    UINTN pe=little(p+60,4);
    if(pe>n-24 || little(p+pe,6)!=0xaa6400004550ULL)return EFI_LOAD_ERROR;
    UINTN count=little(p+pe+6,2),at=pe+24+little(p+pe+20,2);
    if(!count||count>96||at>n||count*40>n-at)return EFI_LOAD_ERROR;
    for(UINTN i=0;i<count;i++){
        UINT8 *s=p+at+40*i;
        if(little(s,8)!=0x6d61726e772eULL)continue; /* .wnram */
        UINTN size=little(s+8,4),rva=little(s+12,4);
        if(size<512||size>1024ULL*1024*1024||size%512||rva>n||size>n-rva||
           little(s+16,4)!=size)return EFI_BAD_BUFFER_SIZE;
        UINT8 *f=p+rva;
        if(little(f+11,2)!=512 || little(f+510,2)!=0xaa55 ||
           little(f+32,4)*512!=size || !little(f+36,4) || f[16]!=2)
            return EFI_VOLUME_CORRUPTED;
        *out=f;*length=size;
        return EFI_SUCCESS;
    }
    return EFI_NOT_FOUND;
}

static EFI_STATUS ram_start(EFI_HANDLE self,EFI_SYSTEM_TABLE *s){
    if(!s->ConOut)return EFI_UNSUPPORTED;
    EFI_BOOT_SERVICES *b=s->BootServices;
    EFI_LOADED_IMAGE_PROTOCOL *img;
    EFI_RAM_DISK_PROTOCOL *ram;
    EFI_DEVICE_PATH_PROTOCOL *dp=NULL,*cursor;
    EFI_PHYSICAL_ADDRESS addr=0;
    UINTN bytes=0;
    UINT8 *p=NULL;
    EFI_STATUS rc;
#define TRY_R(msg,call) do {rc=(call);logcode(s,L##msg,rc);if(EFI_ERROR(rc))return rc;}while(0)
    TRY_R("R01 image ",b->HandleProtocol(self,&loaded,(VOID**)&img));
    EFI_HANDLE driver=NULL;
#ifdef WINNEO_SPLIT
    TRY_R("L01 WinNeo.img ",read_disk(b,img->DeviceHandle,&addr,&bytes));
    UINTN pages=EFI_SIZE_TO_PAGES(bytes);
    rc=b->LocateProtocol(&ramGuid,NULL,(VOID**)&ram);
    logcode(s,L"L02 firmware RAM disk ",rc);
    if(rc==EFI_NOT_FOUND||rc==EFI_UNSUPPORTED){
        rc=private_driver(b,self,img->DeviceHandle,&driver,&ram);
        logcode(s,L"L03 WinNeoDisk ",rc);
    }
    if(EFI_ERROR(rc))goto cleanup;
#else
    TRY_R("R02 FAT32 ",payload(img,&p,&bytes));
    TRY_R("R03 RAM disk protocol ",b->LocateProtocol(&ramGuid,NULL,(VOID**)&ram));
    UINTN pages=EFI_SIZE_TO_PAGES(bytes);
    TRY_R("R04 RAM pages ",b->AllocatePages(AllocateAnyPages,EfiBootServicesData,pages,&addr));
    b->CopyMem((VOID*)(UINTN)addr,p,bytes);
#endif
    rc=ram->Register(addr,bytes,&diskType,NULL,&dp);
    logcode(s,L"R05 register ",rc);
    if(!EFI_ERROR(rc)){
        if(!dp)return EFI_DEVICE_ERROR; /* Never free a possibly attached disk. */
        cursor=dp;
        EFI_HANDLE block=NULL;
        rc=b->LocateDevicePath(&blockGuid,&cursor,&block);
        if(!EFI_ERROR(rc) && cursor->Type==END_DEVICE_PATH_TYPE){
            if(!driver)b->ConnectController(block,NULL,NULL,TRUE);
            cursor=dp;
            rc=b->LocateDevicePath(&fsGuid,&cursor,&ramVolume);
            if(!EFI_ERROR(rc) && (cursor->Type!=END_DEVICE_PATH_TYPE||ramVolume!=block))
                rc=EFI_NO_MAPPING;
        }else if(!EFI_ERROR(rc))rc=EFI_NO_MAPPING;
        logcode(s,L"R06 FAT filesystem ",rc);
        if(!EFI_ERROR(rc)){
            rc=preflight(s,ramVolume);
            if(!EFI_ERROR(rc))rc=run(self,s);
        }
        ramVolume=NULL;
        EFI_STATUS drop=ram->Unregister(dp);
        logcode(s,L"R07 detach ",drop);
        if(EFI_ERROR(drop))return drop;
    }
cleanup:
    if(driver)logcode(s,L"L04 unload ",b->UnloadImage(driver));
    EFI_STATUS freed=b->FreePages(addr,pages);
    return EFI_ERROR(freed)?freed:rc;
}
