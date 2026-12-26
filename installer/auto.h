#include "../drivers/ram/fat.h"
typedef struct { WnFat v; WnEntry e; WnCursor c; } ImageFile;
static int imageRead(void *ctx,WnOffset offset,void *buf,unsigned n){
    ImageFile *f=ctx;
    return offset<=UINT32_MAX && fat_read(&f->v,f->e,&f->c,offset,buf,n);
}
static BOOL validImage(NSString *path){
    NSDictionary *a=[NSFileManager.defaultManager attributesOfItemAtPath:path error:nil];
    if(![a.fileType isEqual:NSFileTypeRegular]||a.fileSize<67108864||a.fileSize>1073741824)return NO;
    NSData * __attribute__((objc_precise_lifetime)) data=[NSData dataWithContentsOfFile:path options:NSDataReadingMappedIfSafe error:nil];
    ImageFile f={0};
    if(!mount_fat(&f.v,data.bytes,data.length))return NO;
    WnEntry root={f.v.root,0,1};
    const uint16_t *names[]={u"sources\\boot.wim",u"Boot\\boot.sdi",u"EFI\\Microsoft\\Boot\\BCD",u"EFI\\Microsoft\\Boot\\bootmgfw.efi"};
    uint8_t buf[65536];
    for(int i=0;i<4;i++){
        f.c=(WnCursor){0};
        if(!fat_open(&f.v,root,names[i],&f.e)||f.e.dir||!wn_check(i,imageRead,&f,buf,sizeof buf))return NO;
    }
    return YES;
}
int checkKit(const char *path){@autoreleasepool{return validImage(@(path));}}
int checkMac(void){@autoreleasepool{return [hardware() hasPrefix:@"H03"];}}
int makeKit(const char *src,const char *dst){@autoreleasepool{
    NSString *msg=buildRam(@(src),@(dst),nil,[NSBundle.mainBundle pathForResource:@"WinNeo" ofType:@"efi"],YES);
    return [msg hasPrefix:@"OK"];
}}
