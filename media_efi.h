#include "pecheck.h"
static int efi_read(void *ctx,WnOffset off,void *buf,unsigned size){
    EFI_FILE_PROTOCOL *f=ctx;
    UINTN n=size;
    return !EFI_ERROR(f->SetPosition(f,off)) && !EFI_ERROR(f->Read(f,&n,buf)) && n==size;
}
static EFI_STATUS preflight(EFI_SYSTEM_TABLE *s,EFI_HANDLE device){
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs;
    EFI_FILE_PROTOCOL *root;
    EFI_BOOT_SERVICES *b=s->BootServices;
    EFI_STATUS rc=b->HandleProtocol(device,&fsGuid,(VOID**)&fs);
    if(EFI_ERROR(rc))return rc;
    rc=fs->OpenVolume(fs,&root);
    if(EFI_ERROR(rc))return rc;
    static CHAR16 *names[]={L"\\sources\\boot.wim",L"\\Boot\\boot.sdi",L"\\EFI\\Microsoft\\Boot\\BCD",name};
    static CHAR16 *labels[]={L"M01 ARM64 WinPE ",L"M02 SDI ",L"M03 BCD ",L"M04 bootmgfw "};
    VOID *buf;
    rc=b->AllocatePool(EfiLoaderData,65536,&buf);
    if(!EFI_ERROR(rc)){
        for(unsigned i=0;i<4;i++){
            EFI_FILE_PROTOCOL *f;
            rc=root->Open(root,&f,names[i],EFI_FILE_MODE_READ,0);
            if(!EFI_ERROR(rc)){
                if(!wn_check(i,efi_read,f,buf,65536))rc=EFI_COMPROMISED_DATA;
                f->Close(f);
            }
            logcode(s,labels[i],rc);
            if(EFI_ERROR(rc))break;
        }
        b->FreePool(buf);
    }
    root->Close(root);
    return rc;
}
