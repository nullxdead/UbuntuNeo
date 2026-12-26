#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#undef NULL
#include "disk.c"
static EFI_GUID fsGuid=EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID;
static CHAR16 name[]=L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi";
static void logcode(EFI_SYSTEM_TABLE *s,CHAR16 *msg,EFI_STATUS rc){assert(rc==0);}
#include "../../media_efi.h"
static EFI_STATUS EFIAPI get(EFI_HANDLE h,EFI_GUID *g,VOID **p){
    assert(h==volume&&same(g,&fsGuid));*p=&fs;return 0;
}
static EFI_STATUS EFIAPI alloc(EFI_MEMORY_TYPE m,UINTN n,VOID **out){
    *out=malloc(n);return *out?0:EFI_OUT_OF_RESOURCES;
}
static EFI_STATUS EFIAPI drop(VOID *p){free(p);return 0;}
static VOID EFIAPI zero(VOID *p,UINTN n,UINT8 x){memset(p,x,n);}
static VOID EFIAPI copy(VOID *p,VOID *q,UINTN n){memcpy(p,q,n);}
static EFI_STATUS EFIAPI install(EFI_HANDLE *h,...){*h=&fs;return 0;}
static EFI_STATUS EFIAPI remove_all(EFI_HANDLE h,...){return 0;}
int main(int argc,char **argv){
    EFI_BOOT_SERVICES services={.HandleProtocol=get,.AllocatePool=alloc,.FreePool=drop,.CopyMem=copy,.SetMem=zero,
        .InstallMultipleProtocolInterfaces=install,.UninstallMultipleProtocolInterfaces=remove_all};
    bs=&services;
    EFI_SYSTEM_TABLE system={.BootServices=bs};
    EFI_DEVICE_PATH_PROTOCOL *dp=NULL;
    EFI_GUID type=EFI_VIRTUAL_DISK_GUID;
    assert(argc==2);
    FILE *f=fopen(argv[1],"rb");assert(f);
    fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);
    UINT8 *p=malloc(n),tmp[512];assert(p&&fread(p,1,n,f)==n);fclose(f);
    assert(api.Register((UINTN)p,n-512,&type,NULL,&dp)==EFI_VOLUME_CORRUPTED);
    assert(!api.Register((UINTN)p,n,&type,NULL,&dp));
    assert(!block.ReadBlocks(&block,1,media.LastBlock,512,tmp)&&!memcmp(tmp,p+n-512,512));
    assert(block.ReadBlocks(&block,1,media.LastBlock+1,512,tmp)==EFI_INVALID_PARAMETER);
    assert(block.WriteBlocks(&block,1,0,512,tmp)==EFI_WRITE_PROTECTED);
    EFI_FILE_PROTOCOL *root;
    assert(!fs.OpenVolume(&fs,&root));
    assert(api.Unregister(dp)==EFI_ACCESS_DENIED);
    assert(!root->Close(root));
    assert(!preflight(&system,volume));
    assert(!api.Unregister(dp));
    assert(!volume&&!opens);
    free(p);puts("EFI RAM BlockIO + SimpleFS + WinPE preflight OK");
}
