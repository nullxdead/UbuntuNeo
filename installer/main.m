#import <Cocoa/Cocoa.h>
#import "hardware.h"
static NSString *stage(NSString *dir, NSString *src) {
    NSFileManager *fm=NSFileManager.defaultManager;
    for (NSString *rel in @[@"sources/boot.wim",@"boot/boot.sdi",@"EFI/Microsoft/Boot/BCD",@"EFI/Microsoft/Boot/bootmgfw.efi"]) {
        NSString *p=[dir stringByAppendingPathComponent:rel];
        NSDictionary *a=[fm attributesOfItemAtPath:p error:nil];
        if (![a.fileType isEqual:NSFileTypeRegular] || !a.fileSize)
            return [@"Отсутствует или пуст файл " stringByAppendingString:rel];
        if ([rel hasSuffix:@".wim"]) {
            NSFileHandle *h=[NSFileHandle fileHandleForReadingAtPath:p];
            NSData *magic=[h readDataOfLength:8];
            [h closeFile];
            if(magic.length!=8||memcmp(magic.bytes,"MSWIM\0\0\0",8))return @"Неверный заголовок boot.wim";
        }
        if ([rel hasSuffix:@".efi"]) {
            NSData *d=[NSData dataWithContentsOfFile:p];
            if(d.length<64 || d.length>67108864) return @"Неверный размер EFI";
            const unsigned char *b=d.bytes;
            uint32_t off; memcpy(&off,b+60,4);
            if(memcmp(b,"MZ",2) || off>d.length-6 || memcmp(b+off,"PE\0\0\x64\xaa",6))
                return @"Требуется Microsoft Boot Manager ARM64";
        }
    }
    NSString *log=[dir stringByAppendingPathComponent:@"WNTEST.LOG"];
    if([fm fileExistsAtPath:log])return @"Сохраните и переместите прежний WNTEST.LOG перед повторным тестом.";
    NSString *out=[dir stringByAppendingPathComponent:@"WinNeo.efi"];
    NSData *data=[NSData dataWithContentsOfFile:src];
    if(!data.length) return @"Нет встроенного WinNeo.efi";
    NSError *err=nil;
    NSString *backup=nil;
    if([fm fileExistsAtPath:out]){
        if(![[fm attributesOfItemAtPath:out error:nil].fileType isEqual:NSFileTypeRegular])
            return @"WinNeo.efi должен быть обычным файлом";
        if(![fm contentsEqualAtPath:src andPath:out]){
        backup=[out stringByAppendingFormat:@".%@.bak",NSUUID.UUID.UUIDString];
        if(![fm copyItemAtPath:out toPath:backup error:&err])return err.localizedDescription;
        }
    }
    if(![data writeToFile:out options:NSDataWritingAtomic error:&err])return err.localizedDescription;
    if(![fm contentsEqualAtPath:src andPath:out])return @"Ошибка сверки после записи";
    if(![@"WNTEST2B" writeToFile:log atomically:YES encoding:NSASCIIStringEncoding error:&err])return err.localizedDescription;
    return backup ? [@"OK · Резервная копия " stringByAppendingString:backup] : @"OK · WinNeo.efi скопирован и проверен";
}
int main(int argc,const char **argv){ @autoreleasepool {
    NSString *src=[NSBundle.mainBundle pathForResource:@"WinNeo" ofType:@"efi"];
    if(argc==2 && !strcmp(argv[1],"--hardware")){puts(hardware().UTF8String);return 0;}
    if(argc==3 && !strcmp(argv[1],"--report")){puts(report(@(argv[2])).UTF8String);return 0;}
    if(argc==3 && !strcmp(argv[1],"--stage")){
        NSString *msg=stage(@(argv[2]),src);
        puts(msg.UTF8String);
        return [msg hasPrefix:@"OK"]?0:1;
    }
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [NSApp activateIgnoringOtherApps:YES];
    NSAlert *a=[NSAlert new];
    a.messageText=@"WinNeo · J700";
    NSString *profile=hardware();
    NSURL *logs=[NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject;
    logs=[logs URLByAppendingPathComponent:@"WinNeo"];
    NSError *err=nil;
    BOOL saved=[NSFileManager.defaultManager createDirectoryAtURL:logs withIntermediateDirectories:YES attributes:nil error:&err] &&
        [profile writeToURL:[logs URLByAppendingPathComponent:@"hardware.txt"] atomically:YES encoding:NSUTF8StringEncoding error:&err];
    a.informativeText=[profile stringByAppendingString:saved?@"\n\nТест USB требует отдельного внешнего FAT и уже работающей UEFI. Автоперезагрузки нет.":err.localizedDescription];
    for(NSString *label in @[@"Подготовить тест USB…",@"Прочитать журнал…",@"Удалить тест с USB…",@"Папка WinPE…",@"Закрыть"])
        [a addButtonWithTitle:label];
    NSInteger action=[a runModal]-NSAlertFirstButtonReturn;
    if(action<0||action>=4)return 0;
    NSOpenPanel *panel=[NSOpenPanel openPanel];
    panel.canChooseDirectories=YES;panel.canChooseFiles=NO;
    panel.prompt=@[@"Записать тестовые файлы",@"Проверить журнал",@"Удалить Probe.efi",@"Добавить WinNeo.efi"][action];
    if([panel runModal]!=NSModalResponseOK)return 0;
    NSString *dir=panel.URL.path;
    NSString *result;
    if(action==1)result=report(dir);
    else if(action==3)result=stage(dir,src);
    else if(!external(panel.URL))result=@"Выберите корень внешнего FAT-тома. Внутренние диски исключены.";
    else result=prepare(dir,[NSBundle.mainBundle pathForResource:@"Probe" ofType:@"efi"],action==2);
    NSAlert *done=[NSAlert new];
    done.messageText=action==1?@"Журнал UEFI":([result hasPrefix:@"OK"]?@"Готово":@"Операция не завершена");
    done.informativeText=result;
    [done runModal];
    return 0;
}}
