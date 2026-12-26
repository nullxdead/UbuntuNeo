#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "arrival.h"
static char logbuf[8192];
static WCHAR input[]=L"?:\\WNTEST.LOG";
static WCHAR output[]=L"?:\\WNPE.LOG";

static int match(WCHAR letter){
    WCHAR root[]={letter,':','\\',0};
    if(GetDriveTypeW(root)!=DRIVE_REMOVABLE)return 0;
    input[0]=letter;
    HANDLE f=CreateFileW(input,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(f==INVALID_HANDLE_VALUE)return 0;
    DWORD got=0;
    BOOL ok=ReadFile(f,logbuf,sizeof logbuf,&got,NULL);
    CloseHandle(f);
    return ok && got<sizeof logbuf && arrival_match(logbuf,got);
}
static DWORD collect(void){
    SYSTEM_INFO info;
    GetNativeSystemInfo(&info);
    if(info.wProcessorArchitecture!=PROCESSOR_ARCHITECTURE_ARM64)return 10;
    HKEY key;
    if(RegOpenKeyExW(HKEY_LOCAL_MACHINE,L"SYSTEM\\CurrentControlSet\\Control\\MiniNT",
                     0,KEY_READ,&key)!=ERROR_SUCCESS)return 11;
    RegCloseKey(key);
    DWORD drives=GetLogicalDrives();
    WCHAR selected=0;
    for(int i=0;i<26;i++){
        if(!(drives&(1UL<<i)) || !match((WCHAR)('A'+i)))continue;
        if(selected)return 12;
        selected=(WCHAR)('A'+i);
    }
    if(!selected || !match(selected))return 13;
    output[0]=selected;
    HANDLE f=CreateFileW(output,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_FLAG_WRITE_THROUGH,NULL);
    if(f==INVALID_HANDLE_VALUE)return 14;
    const char msg[]="WinNeo PE04 ARM64 MiniNT\r\n";
    DWORD done=0;
    BOOL ok=WriteFile(f,msg,sizeof msg-1,&done,NULL)&&done==sizeof msg-1&&FlushFileBuffers(f);
    CloseHandle(f);
    return ok?0:15;
}
void mainCRTStartup(void){ExitProcess(collect());}
