#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#undef NULL
#define WINNEO_RAM
#include "loader.c"
static EFI_LOADED_IMAGE_PROTOCOL im;
static EFI_DEVICE_PATH_PROTOCOL end={END_DEVICE_PATH_TYPE,END_ENTIRE_DEVICE_PATH_SUBTYPE,{4,0}};
static int allocs,registers,fail;
static EFI_STATUS EFIAPI handle(EFI_HANDLE h,EFI_GUID *g,VOID **p){
    if(g!=&loaded)return EFI_NOT_FOUND;
    *p=&im;return 0;
}
static EFI_STATUS EFIAPI pages(EFI_ALLOCATE_TYPE a, EFI_MEMORY_TYPE m,UINTN n,EFI_PHYSICAL_ADDRESS *p){
    if(fail==2)return EFI_OUT_OF_RESOURCES;
    *p=(UINTN)malloc(n*4096);if(!*p)return EFI_OUT_OF_RESOURCES;
    allocs++;return 0;
}
static EFI_STATUS EFIAPI release(EFI_PHYSICAL_ADDRESS p,UINTN n){free((void*)(UINTN)p);allocs--;return 0;}
static VOID EFIAPI copy(VOID *d,VOID *s,UINTN n){memcpy(d,s,n);}
static EFI_STATUS EFIAPI attach(UINT64 start,UINT64 len,EFI_GUID *type,EFI_DEVICE_PATH *parent,EFI_DEVICE_PATH_PROTOCOL **dp){
    if(fail==3)return EFI_DEVICE_ERROR;
    if(((UINT8*)(UINTN)start)[510]!=0x55)return EFI_VOLUME_CORRUPTED;
    registers++;*dp=&end;return 0;
}
static EFI_STATUS EFIAPI detach(EFI_DEVICE_PATH_PROTOCOL *dp){registers--;return 0;}
static EFI_RAM_DISK_PROTOCOL ram={attach,detach};
static EFI_STATUS EFIAPI locate(EFI_GUID *g,VOID *r,VOID **p){
    if(fail==1)return EFI_NOT_FOUND;
    *p=&ram;return 0;
}
static EFI_STATUS EFIAPI find(EFI_GUID *g,EFI_DEVICE_PATH_PROTOCOL **dp,EFI_HANDLE *h){
    return EFI_NO_MEDIA;
}
static EFI_STATUS EFIAPI output(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *p,CHAR16 *str){return 0;}
static void put32(UINT8 *p,UINT32 x){memcpy(p,&x,4);}
int main(int argc,char **argv){
    UINT8 *disk;
    UINTN len;
    UINT8 data[1024]={0};
    im.ImageBase=data;im.ImageSize=sizeof data;
    data[0]='M';data[1]='Z';data[60]=64;
    memcpy(data+64,"PE\0\0\x64\xaa\1",7);
    memcpy(data+88,".wnram",6);
    put32(data+96,512);put32(data+100,512);put32(data+104,512);
    data[524]=2;data[528]=2;data[544]=1;data[548]=1;
    data[1022]=0x55;data[1023]=0xaa;
    if(payload(&im,&disk,&len)||disk!=data+512||len!=512)return 1;
    im.ImageSize--;
    if(!EFI_ERROR(payload(&im,&disk,&len)))return 2;
    im.ImageSize++;
    EFI_BOOT_SERVICES bs={.HandleProtocol=handle,.LocateProtocol=locate,.AllocatePages=pages,
        .FreePages=release,.LocateDevicePath=find,.CopyMem=copy};
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL out={.OutputString=output};
    EFI_SYSTEM_TABLE st={.BootServices=&bs,.ConOut=&out};
    EFI_STATUS codes[]={EFI_NO_MEDIA,EFI_NOT_FOUND,EFI_OUT_OF_RESOURCES,EFI_DEVICE_ERROR};
    for(fail=0;fail<4;fail++)
        if(entry(&st,&st)!=codes[fail] || allocs || registers)return 3+fail;
    if(argc==3){
        /* Only load the locally built template, never run the PE. */
        FILE *f=fopen(argv[1],"rb");if(!f)return 10;
        UINT8 hdr[1024];if(fread(hdr,1,1024,f)!=1024)return 11;
        UINTN e=little(hdr+60,4);if(e>700)return 12;
        im.ImageSize=little(hdr+e+80,4);
        if(im.ImageSize<1024||im.ImageSize>1073741824)return 13;
        UINT8 *base=calloc(1,im.ImageSize);if(!base)return 14;
        im.ImageBase=base;memcpy(base,hdr,1024);
        UINTN pos=e+24+little(hdr+e+20,2);
        for(UINTN i=0;i<little(hdr+e+6,2);i++,pos+=40){
            if(pos>984)return 15;
            UINT8 *q=hdr+pos;
            UINTN r=little(q+12,4),size=little(q+16,4);
            if(r+size>im.ImageSize||fseek(f,little(q+20,4),SEEK_SET)||
               fread(base+r,1,size,f)!=size)return 16;
        }
        fclose(f);
        if(payload(&im,&disk,&len))return 17;
        f=fopen(argv[2],"wbx");if(!f||fwrite(disk,1,len,f)!=len||fclose(f))return 18;
        printf("FAT32 bytes %llu\n",(unsigned long long)len);
        free(base);
    }
    return 0;
}
