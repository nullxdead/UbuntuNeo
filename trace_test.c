#include "loader.c"
static CHAR8 disk[512]="WNTEST2P";
static UINTN cursor,flushes;
static EFI_STATUS EFIAPI close_file(EFI_FILE_PROTOCOL *f){return EFI_SUCCESS;}
static EFI_STATUS EFIAPI flush(EFI_FILE_PROTOCOL *f){flushes++;return EFI_SUCCESS;}
static EFI_STATUS EFIAPI seek(EFI_FILE_PROTOCOL *f,UINT64 pos){cursor=pos;return EFI_SUCCESS;}
static EFI_STATUS EFIAPI rd(EFI_FILE_PROTOCOL *f,UINTN *n,VOID *buf){
    if(*n>sizeof disk-cursor)return EFI_VOLUME_FULL;
    for(UINTN i=0;i<*n;i++)((CHAR8*)buf)[i]=disk[cursor++];
    return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI wr(EFI_FILE_PROTOCOL *f,UINTN *n,VOID *buf){
    if(*n>sizeof disk-cursor)return EFI_VOLUME_FULL;
    for(UINTN i=0;i<*n;i++)disk[cursor++]=((CHAR8*)buf)[i];
    return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI op(EFI_FILE_PROTOCOL *f,EFI_FILE_PROTOCOL **child,CHAR16 *name,UINT64 flags,UINT64 attr){
    if(flags!=3)return EFI_ACCESS_DENIED;
    *child=f;cursor=0;return EFI_SUCCESS;
}
static EFI_FILE_PROTOCOL fileio={.Open=op,.Read=rd,.Write=wr,.SetPosition=seek,.Flush=flush,.Close=close_file};
static EFI_STATUS EFIAPI vol(EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *f,EFI_FILE_PROTOCOL **root){*root=&fileio;return 0;}
static EFI_SIMPLE_FILE_SYSTEM_PROTOCOL fs={.OpenVolume=vol};
static EFI_LOADED_IMAGE_PROTOCOL im;
static EFI_STATUS EFIAPI handle(EFI_HANDLE h,EFI_GUID *g,VOID **p){
    *p=g==&loaded?(VOID*)&im:(VOID*)&fs;return 0;
}
static EFI_STATUS EFIAPI output(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *p, CHAR16 *str){return 0;}
int main(void){
    EFI_BOOT_SERVICES bs={.HandleProtocol=handle};
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL out={.OutputString=output};
    EFI_SYSTEM_TABLE st={.BootServices=&bs,.ConOut=&out};
    if(entry(&st,&st)!=EFI_NOT_FOUND || flushes!=4 || journal || !probeOnly)return 1;
    if(entry(&st,&st)!=EFI_ACCESS_DENIED || flushes!=4)return 2;
    return 0;
}
