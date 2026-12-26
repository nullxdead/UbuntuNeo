#include <Protocol/SimpleFileSystem.h>
#include <Guid/Fdt.h>
static EFI_GUID fsGuid=EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID;
static EFI_GUID fdtGuid=FDT_TABLE_GUID;
static EFI_FILE_PROTOCOL *journal;
static BOOLEAN probeOnly;
static void finish_log(void){
    if(journal){journal->Close(journal);journal=NULL;}
}
static BOOLEAN append_log(CHAR8 *p,UINTN n){
    UINTN written=n;
    if(!journal || EFI_ERROR(journal->Write(journal,&written,p)) || written!=n ||
       EFI_ERROR(journal->Flush(journal))){
        finish_log();
        return FALSE;
    }
    return TRUE;
}
/* Never create a file or search other volumes. Consume the single-use
 * marker before proceeding, so a second boot preserves the first log. */
static EFI_STATUS open_log(EFI_HANDLE self,EFI_BOOT_SERVICES *b){
    EFI_LOADED_IMAGE_PROTOCOL *img;
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs;
    EFI_FILE_PROTOCOL *root,*f;
    if(EFI_ERROR(b->HandleProtocol(self,&loaded,(VOID**)&img)) ||
       EFI_ERROR(b->HandleProtocol(img->DeviceHandle,&fsGuid,(VOID**)&fs)))
        return EFI_NOT_FOUND;
    EFI_STATUS r=fs->OpenVolume(fs,&root);
    if(EFI_ERROR(r))return r;
    r=root->Open(root,&f,L"\\WNTEST.LOG",EFI_FILE_MODE_READ|EFI_FILE_MODE_WRITE,0);
    root->Close(root);
    if(EFI_ERROR(r))return r;
    CHAR8 marker[8];
    UINTN n=8;
    r=f->Read(f,&n,marker);
    if(EFI_ERROR(r)||n!=8){f->Close(f);return EFI_ACCESS_DENIED;}
    for(UINTN i=0;i<7;i++)if(marker[i]!="WNTEST2"[i]){
        f->Close(f);return EFI_ACCESS_DENIED;
    }
    if(marker[7]!='P' && marker[7]!='B'){f->Close(f);return EFI_ACCESS_DENIED;}
    probeOnly=marker[7]=='P';
    if(EFI_ERROR(f->SetPosition(f,0))){f->Close(f);return EFI_DEVICE_ERROR;}
    journal=f;
    return append_log("WNUSED2\n",8)?EFI_SUCCESS:EFI_DEVICE_ERROR;
}
static void record(CHAR16 *label,CHAR16 *status){
    if(!journal)return;
    CHAR8 line[128];
    UINTN n=0;
    while(*label && n<100)line[n++]=(CHAR8)*label++;
    while(*status && n<sizeof line)line[n++]=(CHAR8)*status++;
    append_log(line,n);
}
