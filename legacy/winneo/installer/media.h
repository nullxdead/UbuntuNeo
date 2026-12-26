#import <fcntl.h>
#import <errno.h>
/* File-level macOS test. Never opens a raw device. */
static NSString *mediaTest(NSString *dir){
    NSString *path=[dir stringByAppendingPathComponent:
        [NSString stringWithFormat:@"WN-%@.tmp",NSUUID.UUID.UUIDString]];
    const char *name=path.fileSystemRepresentation;
    int fd=open(name,O_RDWR|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
    if(fd<0)return @"Не удалось создать новый тестовый файл";
    NSMutableData *data=[NSMutableData dataWithLength:8*1024*1024];
    arc4random_buf(data.mutableBytes,data.length);
    BOOL good=YES;
    for(NSUInteger i=0;i<data.length;i+=65536){
        if(write(fd,(const char*)data.bytes+i,65536)!=65536){good=NO;break;}
    }
    if(fsync(fd)!=0||fcntl(fd,F_NOCACHE,1)!=0||lseek(fd,0,SEEK_SET)!=0)good=NO;
    unsigned char buf[65536];
    for(NSUInteger i=0;good && i<data.length;i+=sizeof buf){
        if(read(fd,buf,sizeof buf)!=sizeof buf || memcmp(buf,(const char*)data.bytes+i,sizeof buf))good=NO;
    }
    if(close(fd)!=0)good=NO;
    if(unlink(name)!=0)return [@"Остался тестовый файл " stringByAppendingString:path.lastPathComponent];
    return good?@"OK · 8 МиБ записаны и сверены в macOS. Драйвер Windows не проверен.":@"Не удалось завершить запись и сверку. Тестовый файл удалён.";
}
