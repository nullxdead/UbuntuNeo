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
#include "../drivers/ans/j700_ans.h"
static BOOL windowAt(NSData *ranges,NSData *reg,unsigned i,struct wn_bar *out){
    if(!ranges.length||ranges.length%24||reg.length%16||i>=reg.length/16)return NO;
    uint64_t a[2];memcpy(a,(const char*)reg.bytes+16*i,16);
    unsigned hits=0;
    for(NSUInteger at=0;at<ranges.length;at+=24){
        uint64_t r[3];memcpy(r,(const char*)ranges.bytes+at,24);
        uint64_t delta=a[0]-r[0];
        if(a[0]>=r[0] && delta<r[2] && a[1]<=r[2]-delta && delta<=UINT64_MAX-r[1]){
            *out=(struct wn_bar){r[1]+delta,a[1]};hits++;
        }
    }
    return hits==1;
}
static BOOL ansProfile(struct wn_ans_hw *h){
    NSData *ranges=prop("IODeviceTree:/arm-io",CFSTR("ranges"));
    NSData *reg=prop("IODeviceTree:/arm-io/ans",CFSTR("reg"));
    NSData *irq=prop("IODeviceTree:/arm-io/ans",CFSTR("interrupts"));
    NSData *vers=prop("IODeviceTree:/arm-io/sart-ans",CFSTR("sart-version"));
    if(irq.length!=20||vers.length!=4)return NO;
    memcpy(&h->irq,(const char*)irq.bytes+16,4);
    memcpy(&h->sart_version,vers.bytes,4);
    h->secure=prop("IODeviceTree:/arm-io/ans",CFSTR("nvme-secure-bar"))!=nil;
    return windowAt(ranges,reg,3,&h->nvmmu)&&windowAt(ranges,reg,9,&h->nvme)&&
        windowAt(ranges,prop("IODeviceTree:/arm-io/sart-ans",CFSTR("reg")),0,&h->sart)&&wn_ans_j700(h);
}
