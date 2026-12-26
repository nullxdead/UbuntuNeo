/* Private, single-volume EFI boot service driver. Read-only, no hardware IO. */
#include <Uefi.h>
#include <Protocol/LoadedImage.h>
#include <Protocol/DevicePath.h>
#include <Protocol/BlockIo.h>
#include <Protocol/SimpleFileSystem.h>
#include <Protocol/RamDisk.h>
#include <Guid/FileInfo.h>
#include <Guid/FileSystemInfo.h>
#include "fat.h"
#include "private.h"
static EFI_GUID privateId=WN_MOUNT_GUID,blockId=EFI_BLOCK_IO_PROTOCOL_GUID,
    fsId=EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID,pathId=EFI_DEVICE_PATH_PROTOCOL_GUID,
    imageId=EFI_LOADED_IMAGE_PROTOCOL_GUID,infoId=EFI_FILE_INFO_ID,volumeId=EFI_FILE_SYSTEM_INFO_ID;
static EFI_BOOT_SERVICES *bs;
static EFI_HANDLE volume;
static UINT8 *storage;
static WnFat fat;
static UINTN opens;
#pragma pack(push,1)
static struct { MEDIA_RAM_DISK_DEVICE_PATH node; EFI_DEVICE_PATH_PROTOCOL end; } device;
#pragma pack(pop)
static EFI_BLOCK_IO_MEDIA media={.MediaId=1,.MediaPresent=TRUE,.ReadOnly=TRUE,.BlockSize=512,.IoAlign=1};
static EFI_STATUS EFIAPI reset(EFI_BLOCK_IO_PROTOCOL *io,BOOLEAN extended){return storage?EFI_SUCCESS:EFI_NO_MEDIA;}
static EFI_STATUS EFIAPI blocks(EFI_BLOCK_IO_PROTOCOL *io,UINT32 id,EFI_LBA lba,UINTN n,VOID *p){
    if(!storage)return EFI_NO_MEDIA;
    if(id!=media.MediaId)return EFI_MEDIA_CHANGED;
    if(n%512)return EFI_BAD_BUFFER_SIZE;
    if(!n)return EFI_SUCCESS;
    if(!p||lba>media.LastBlock||n/512>media.LastBlock-lba+1)return EFI_INVALID_PARAMETER;
    bs->CopyMem(p,storage+lba*512,n);
    return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI no_write(EFI_BLOCK_IO_PROTOCOL *io,UINT32 id,EFI_LBA lba,UINTN n,VOID *p){return EFI_WRITE_PROTECTED;}
static EFI_STATUS EFIAPI sync_blocks(EFI_BLOCK_IO_PROTOCOL *io){return EFI_SUCCESS;}
static EFI_BLOCK_IO_PROTOCOL block={EFI_BLOCK_IO_PROTOCOL_REVISION,&media,reset,blocks,no_write,sync_blocks};
typedef struct {
    EFI_FILE_PROTOCOL io;
    WnEntry item;
    WnCursor cache;
    UINT64 pos;
    CHAR16 name[256];
    UINTN chars;
} File;
static EFI_STATUS make_file(WnEntry item,CHAR16 *name,EFI_FILE_PROTOCOL **out);
static EFI_STATUS EFIAPI file_open(EFI_FILE_PROTOCOL *io,EFI_FILE_PROTOCOL **out,CHAR16 *path,UINT64 mode,UINT64 attr){
    if(!path||!out)return EFI_INVALID_PARAMETER;
    if(mode!=EFI_FILE_MODE_READ)return EFI_WRITE_PROTECTED;
    WnEntry item;
    if(!fat_open(&fat,((File*)io)->item,path,&item))return EFI_NOT_FOUND;
    CHAR16 *base=path;
    while(*path)if(*path++=='\\')base=path;
    return make_file(item,base,out);
}
static EFI_STATUS EFIAPI file_close(EFI_FILE_PROTOCOL *io){opens--;return bs->FreePool(io);}
static EFI_STATUS EFIAPI file_delete(EFI_FILE_PROTOCOL *io){file_close(io);return EFI_WARN_DELETE_FAILURE;}
static EFI_STATUS EFIAPI file_read(EFI_FILE_PROTOCOL *io,UINTN *n,VOID *p){
    File *f=(File*)io;
    if(!n||(!p&&*n))return EFI_INVALID_PARAMETER;
    if(f->item.dir)return EFI_UNSUPPORTED;
    if(f->pos>f->item.size)return EFI_DEVICE_ERROR;
    UINTN take=f->item.size-f->pos;if(take>*n)take=*n;
    if(!fat_read(&fat,f->item,&f->cache,f->pos,p,take))return EFI_VOLUME_CORRUPTED;
    f->pos+=take;*n=take;return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI file_write(EFI_FILE_PROTOCOL *io,UINTN *n,VOID *p){return EFI_WRITE_PROTECTED;}
static EFI_STATUS EFIAPI position(EFI_FILE_PROTOCOL *io,UINT64 *pos){
    if(!pos)return EFI_INVALID_PARAMETER;
    if(((File*)io)->item.dir)return EFI_UNSUPPORTED;
    *pos=((File*)io)->pos;return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI seek_file(EFI_FILE_PROTOCOL *io,UINT64 pos){
    File *f=(File*)io;
    if(f->item.dir && pos)return EFI_UNSUPPORTED;
    f->pos=pos==MAX_UINT64?f->item.size:pos;return EFI_SUCCESS;
}
static int same(EFI_GUID *a,EFI_GUID *b){
    for(UINTN i=0;i<16;i++)if(((UINT8*)a)[i]!=((UINT8*)b)[i])return 0;
    return 1;
}
static EFI_STATUS EFIAPI info(EFI_FILE_PROTOCOL *io,EFI_GUID *kind,UINTN *n,VOID *buf){
    File *f=(File*)io;
    if(!kind||!n)return EFI_INVALID_PARAMETER;
    BOOLEAN isFile=same(kind,&infoId);
    if(!isFile&&!same(kind,&volumeId))return EFI_UNSUPPORTED;
    UINTN need=isFile?SIZE_OF_EFI_FILE_INFO+2*(f->chars+1):SIZE_OF_EFI_FILE_SYSTEM_INFO+2;
    if(*n<need){*n=need;return EFI_BUFFER_TOO_SMALL;}
    if(!buf)return EFI_INVALID_PARAMETER;
    *n=need;bs->SetMem(buf,need,0);
    if(isFile){
        EFI_FILE_INFO *p=buf;
        p->Size=need;p->FileSize=f->item.size;
        p->PhysicalSize=(p->FileSize+fat.cluster_size-1)/fat.cluster_size*fat.cluster_size;
        p->Attribute=EFI_FILE_READ_ONLY|(f->item.dir?EFI_FILE_DIRECTORY:0);
        bs->CopyMem(p->FileName,f->name,2*f->chars);
    }else{
        EFI_FILE_SYSTEM_INFO *p=buf;
        p->Size=need;p->ReadOnly=TRUE;p->VolumeSize=(media.LastBlock+1)*512;p->BlockSize=512;
    }
    return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI set_info(EFI_FILE_PROTOCOL *io,EFI_GUID *id,UINTN n,VOID *p){return EFI_WRITE_PROTECTED;}
static EFI_STATUS EFIAPI file_flush(EFI_FILE_PROTOCOL *io){return EFI_SUCCESS;}
static EFI_FILE_PROTOCOL methods={
    .Revision=EFI_FILE_PROTOCOL_REVISION,.Open=file_open,.Close=file_close,.Delete=file_delete,
    .Read=file_read,.Write=file_write,.GetPosition=position,.SetPosition=seek_file,
    .GetInfo=info,.SetInfo=set_info,.Flush=file_flush
};
static EFI_STATUS make_file(WnEntry item,CHAR16 *name,EFI_FILE_PROTOCOL **out){
    File *f;
    EFI_STATUS rc=bs->AllocatePool(EfiBootServicesData,sizeof *f,(VOID**)&f);
    if(EFI_ERROR(rc))return rc;
    bs->SetMem(f,sizeof *f,0);bs->CopyMem(&f->io,&methods,sizeof methods);
    f->item=item;
    while(name[f->chars]&&f->chars<255){f->name[f->chars]=name[f->chars];f->chars++;}
    opens++;*out=&f->io;return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI root_open(EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs,EFI_FILE_PROTOCOL **out){
    if(!out)return EFI_INVALID_PARAMETER;
    return make_file((WnEntry){fat.root,0,1},L"",out);
}
static EFI_SIMPLE_FILE_SYSTEM_PROTOCOL fs={EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_REVISION,root_open};
static EFI_STATUS EFIAPI attach(UINT64 addr,UINT64 n,EFI_GUID *type,EFI_DEVICE_PATH *parent,EFI_DEVICE_PATH_PROTOCOL **out){
    if(volume)return EFI_ALREADY_STARTED;
    if(!addr||!n||n>MAX_UINT64-addr||!out||!type||parent)return EFI_INVALID_PARAMETER;
    if(!mount_fat(&fat,(VOID*)(UINTN)addr,n))return EFI_VOLUME_CORRUPTED;
    storage=(VOID*)(UINTN)addr;
    media.LastBlock=n/512-1;
    device.node.Header=(EFI_DEVICE_PATH_PROTOCOL){MEDIA_DEVICE_PATH,MEDIA_RAM_DISK_DP,{sizeof device.node,0}};
    device.end=(EFI_DEVICE_PATH_PROTOCOL){END_DEVICE_PATH_TYPE,END_ENTIRE_DEVICE_PATH_SUBTYPE,{4,0}};
    device.node.TypeGuid=*type;
    device.node.StartingAddr[0]=addr;device.node.StartingAddr[1]=addr>>32;
    UINT64 last=addr+n-1;
    device.node.EndingAddr[0]=last;device.node.EndingAddr[1]=last>>32;
    EFI_STATUS rc=bs->InstallMultipleProtocolInterfaces(&volume,&pathId,&device,&blockId,&block,&fsId,&fs,NULL);
    if(EFI_ERROR(rc)){storage=NULL;volume=NULL;return rc;}
    *out=&device.node.Header;return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI detach(EFI_DEVICE_PATH_PROTOCOL *p){
    if(!volume||p!=&device.node.Header)return EFI_NOT_FOUND;
    if(opens)return EFI_ACCESS_DENIED;
    EFI_STATUS rc=bs->UninstallMultipleProtocolInterfaces(volume,&fsId,&fs,&blockId,&block,&pathId,&device,NULL);
    if(!EFI_ERROR(rc)){storage=NULL;volume=NULL;}
    return rc;
}
static EFI_RAM_DISK_PROTOCOL api={attach,detach};
static EFI_STATUS EFIAPI unload(EFI_HANDLE self){
    if(volume||opens)return EFI_ACCESS_DENIED;
    return bs->UninstallProtocolInterface(self,&privateId,&api);
}
EFI_STATUS EFIAPI entry(EFI_HANDLE self,EFI_SYSTEM_TABLE *s){
    bs=s->BootServices;
    EFI_LOADED_IMAGE_PROTOCOL *img;
    EFI_STATUS rc=bs->HandleProtocol(self,&imageId,(VOID**)&img);
    if(EFI_ERROR(rc))return rc;
    img->Unload=unload;
    return bs->InstallProtocolInterface(&self,&privateId,EFI_NATIVE_INTERFACE,&api);
}
