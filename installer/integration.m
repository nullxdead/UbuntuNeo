#define main installer_main
#import "main.m"
#undef main
int main(int argc,const char **argv){ @autoreleasepool {
    if(argc!=3)return 1;
    NSString *source=@(argv[1]),*target=@(argv[2]);
    if(![target.lastPathComponent hasPrefix:@"WNPELAB"])return 2;
    NSString *test=mediaTest(target);
    puts(test.UTF8String);
    if(![test hasPrefix:@"OK"])return 3;
    NSString *r=copyPE(source,target,@"build/WinNeo.efi");
    puts(r.UTF8String);
    if(![r hasPrefix:@"OK"])return 4;
    return [copyPE(source,target,@"build/WinNeo.efi") hasPrefix:@"OK"]?5:0;
}}
