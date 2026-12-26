/* Host adapter for the exact preflight() path. Uses read-only files.
   No LoadImage or StartImage and no execution of the media. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#undef NULL
#include "loader.c"
static FILE *stream;
static EFI_FILE_PROTOCOL root,childFile;
static EFI_SIMPLE_FILE_SYSTEM_PROTOCOL fs;
static EFI_STATUS EFIAPI handle(EFI_HANDLE h,EFI_GUID *g,VOID **out){
    if(g!=&fsGuid)return EFI_NOT_FOUND;
    *out=&fs;return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI pool(EFI_MEMORY_TYPE t,UINTN n,VOID **out){
    *out=malloc(n);return *out?EFI_SUCCESS:EFI_OUT_OF_RESOURCES;
}
static EFI_STATUS EFIAPI release(VOID *p){free(p);return EFI_SUCCESS;}
static EFI_STATUS EFIAPI volume(EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *p,EFI_FILE_PROTOCOL **out){
    *out=&root;return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI open_file(EFI_FILE_PROTOCOL *f,EFI_FILE_PROTOCOL **out,CHAR16 *name,UINT64 flags,UINT64 attr){
    if(flags!=EFI_FILE_MODE_READ||f!=&root||*name!='\\'||stream)return EFI_ACCESS_DENIED;
    char path[128];
    unsigned i=0;
    for(name++;*name;name++){
        if(i>=sizeof path-1 || *name>127)return EFI_INVALID_PARAMETER;
        path[i++]=*name=='\\'?'/':(char)*name;
    }
    path[i]=0;
    stream=fopen(path,"rb");
    if(!stream)return EFI_NOT_FOUND;
    *out=&childFile;
    return EFI_SUCCESS;
}
static EFI_STATUS EFIAPI close_file(EFI_FILE_PROTOCOL *f){
    if(f==&childFile){fclose(stream);stream=NULL;}
    return 0;
}
static EFI_STATUS EFIAPI seek(EFI_FILE_PROTOCOL *f,UINT64 off){
    return fseeko(stream,off,SEEK_SET)?EFI_DEVICE_ERROR:EFI_SUCCESS;
}
static EFI_STATUS EFIAPI rd(EFI_FILE_PROTOCOL *f,UINTN *n,VOID *buf){
    *n=fread(buf,1,*n,stream);return ferror(stream)?EFI_DEVICE_ERROR:EFI_SUCCESS;
}
static EFI_STATUS EFIAPI output(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *p,CHAR16 *text){
    while(*text)putchar(*text++);
    return EFI_SUCCESS;
}
int main(int argc,char **argv){
    if(argc!=2||chdir(argv[1]))return 2;
    EFI_BOOT_SERVICES b={.HandleProtocol=handle,.AllocatePool=pool,.FreePool=release};
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL out={.OutputString=output};
    EFI_SYSTEM_TABLE s={.BootServices=&b,.ConOut=&out};
    fs.OpenVolume=volume;
    root.Open=open_file;root.Close=close_file;
    childFile.Read=rd;childFile.SetPosition=seek;childFile.Close=close_file;
    return EFI_ERROR(preflight(&s,&root))||stream!=NULL;
}
