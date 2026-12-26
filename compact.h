#include "drivers/ram/private.h"
#include "drivers/ram/fat.h"
static EFI_STATUS private_driver(EFI_BOOT_SERVICES *b,EFI_HANDLE self,EFI_HANDLE source,
                                 EFI_HANDLE *driver,EFI_RAM_DISK_PROTOCOL **ram){
    EFI_GUID id=WN_MOUNT_GUID;
    EFI_DEVICE_PATH_PROTOCOL *dev;
    EFI_DEVICE_PATH_UTILITIES_PROTOCOL *u;
    struct {EFI_DEVICE_PATH_PROTOCOL header;CHAR16 text[16];} node={
        {MEDIA_DEVICE_PATH,MEDIA_FILEPATH_DP,{4+sizeof(L"\\WinNeoDisk.efi"),0}},L"\\WinNeoDisk.efi"};
    EFI_STATUS rc=b->HandleProtocol(source,&path,(VOID**)&dev);
    if(EFI_ERROR(rc))return rc;
    rc=b->LocateProtocol(&utils,NULL,(VOID**)&u);
    if(EFI_ERROR(rc))return rc;
    EFI_DEVICE_PATH_PROTOCOL *target=u->AppendDeviceNode(dev,&node.header);
    if(!target)return EFI_OUT_OF_RESOURCES;
    EFI_HANDLE child=NULL;
    rc=b->LoadImage(FALSE,self,target,NULL,0,&child);
    b->FreePool(target);
    if(EFI_ERROR(rc)){if(child)b->UnloadImage(child);return rc;}
    rc=b->StartImage(child,NULL,NULL);
    if(EFI_ERROR(rc))return rc;
    *driver=child;
    return b->HandleProtocol(child,&id,(VOID**)ram);
}
static EFI_STATUS read_disk(EFI_BOOT_SERVICES *b,EFI_HANDLE source,EFI_PHYSICAL_ADDRESS *addr,UINTN *bytes){
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs;
    EFI_FILE_PROTOCOL *root=NULL,*f=NULL;
    UINT64 n=0;
    EFI_STATUS rc=b->HandleProtocol(source,&fsGuid,(VOID**)&fs);
    if(EFI_ERROR(rc))return rc;
    rc=fs->OpenVolume(fs,&root);
    if(EFI_ERROR(rc))return rc;
    rc=root->Open(root,&f,L"\\WinNeo.img",EFI_FILE_MODE_READ,0);
    root->Close(root);
    if(EFI_ERROR(rc))return rc;
    rc=f->SetPosition(f,MAX_UINT64);
    if(!EFI_ERROR(rc))rc=f->GetPosition(f,&n);
    if(!EFI_ERROR(rc))rc=f->SetPosition(f,0);
    if(!EFI_ERROR(rc)&&(n<67108864||n>1073741824||n%512))rc=EFI_BAD_BUFFER_SIZE;
    if(!EFI_ERROR(rc)){
        rc=b->AllocatePages(AllocateAnyPages,EfiBootServicesData,EFI_SIZE_TO_PAGES(n),addr);
        if(!EFI_ERROR(rc)){
            UINT8 *p=(VOID*)(UINTN)*addr;
            for(UINTN pos=0;pos<n;){
                UINTN want=n-pos>1048576?1048576:n-pos,got=want;
                rc=f->Read(f,&got,p+pos);
                if(EFI_ERROR(rc))break;
                if(!got||got>want){rc=EFI_DEVICE_ERROR;break;}
                pos+=got;
            }
            WnFat v;
            if(!EFI_ERROR(rc)&&!mount_fat(&v,p,n))rc=EFI_VOLUME_CORRUPTED;
            if(EFI_ERROR(rc))b->FreePages(*addr,EFI_SIZE_TO_PAGES(n));
            else *bytes=n;
        }
    }
    f->Close(f);
    return rc;
}
