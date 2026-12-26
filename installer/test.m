#import <Cocoa/Cocoa.h>
#import "hardware.h"
int main(int argc,const char **argv){@autoreleasepool{
    NSString *d=@(argv[1]),*src=@"build/Probe.efi";
    if(external([NSURL fileURLWithPath:d]))return 1;
    if(![prepare(d,src,NO) hasPrefix:@"OK"])return 2;
    if([prepare(d,src,NO) hasPrefix:@"OK"])return 3;
    if(![report(d) hasPrefix:@"Нет отметки"])return 4;
    NSString *log=[d stringByAppendingPathComponent:@"WNTEST.LOG"];
    [@"WNUSED2\nU01 missing ACPI 0x800000000000000E\r\n" writeToFile:log atomically:YES encoding:NSASCIIStringEncoding error:nil];
    if(![report(d) hasPrefix:@"Проверка ACPI"])return 5;
    if([prepare(d,@"build/WinNeo.efi",YES) hasPrefix:@"OK"])return 6;
    if(![prepare(d,src,YES) hasPrefix:@"OK"])return 7;
    return ![NSFileManager.defaultManager fileExistsAtPath:log];
}}
