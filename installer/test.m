#import <Cocoa/Cocoa.h>
#import "hardware.h"
#import "media.h"
#import "plan.h"
int main(int argc,const char **argv){@autoreleasepool{
    NSString *d=@(argv[1]),*src=@"build/Probe.efi";
    if(candidate(@[]) || ![mediaTest(d) hasPrefix:@"OK"])return 8;
    if(external([NSURL fileURLWithPath:d]))return 1;
    if(![prepare(d,src,NO) hasPrefix:@"OK"])return 2;
    if([prepare(d,src,NO) hasPrefix:@"OK"])return 3;
    if(![report(d) hasPrefix:@"Нет отметки"])return 4;
    NSString *log=[d stringByAppendingPathComponent:@"WNTEST.LOG"];
    [@"WNUSED2\nU01 missing ACPI 0x800000000000000E\r\n" writeToFile:log atomically:YES encoding:NSASCIIStringEncoding error:nil];
    if(![report(d) hasPrefix:@"Проверка ACPI"])return 5;
    [@"WNUSED2\nU07 calling StartImage 0x0000000000000000\r\n" writeToFile:log atomically:YES encoding:NSASCIIStringEncoding error:nil];
    if([report(d) hasPrefix:@"PE04"])return 9;
    [@"WinNeo PE04 ARM64 MiniNT\r\n" writeToFile:[d stringByAppendingPathComponent:@"WNPE.LOG"] atomically:YES encoding:NSASCIIStringEncoding error:nil];
    if(![report(d) hasPrefix:@"PE04"])return 10;
    if([prepare(d,@"build/WinNeo.efi",YES) hasPrefix:@"OK"])return 6;
    if(![prepare(d,src,YES) hasPrefix:@"OK"])return 7;
    return ![NSFileManager.defaultManager fileExistsAtPath:log];
}}
