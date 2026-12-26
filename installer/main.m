#import <Cocoa/Cocoa.h>
static NSString *stage(NSString *dir, NSString *src) {
    NSFileManager *fm=NSFileManager.defaultManager;
    for (NSString *rel in @[@"sources/boot.wim",@"boot/boot.sdi",@"EFI/Microsoft/Boot/BCD",@"EFI/Microsoft/Boot/bootmgfw.efi"]) {
        NSString *p=[dir stringByAppendingPathComponent:rel];
        NSDictionary *a=[fm attributesOfItemAtPath:p error:nil];
        if (![a.fileType isEqual:NSFileTypeRegular] || !a.fileSize)
            return [@"Отсутствует или пуст файл " stringByAppendingString:rel];
        if ([rel hasSuffix:@".efi"]) {
            NSData *d=[NSData dataWithContentsOfFile:p];
            if(d.length<64 || d.length>67108864) return @"Неверный размер EFI";
            const unsigned char *b=d.bytes;
            uint32_t off; memcpy(&off,b+60,4);
            if(memcmp(b,"MZ",2) || off>d.length-6 || memcmp(b+off,"PE\0\0\x64\xaa",6))
                return @"Требуется Microsoft Boot Manager ARM64";
        }
    }
    NSString *out=[dir stringByAppendingPathComponent:@"WinNeo.efi"];
    NSData *data=[NSData dataWithContentsOfFile:src];
    if(!data.length) return @"Нет встроенного WinNeo.efi";
    NSError *err=nil;
    NSString *backup=nil;
    if([fm fileExistsAtPath:out]){
        if(![[fm attributesOfItemAtPath:out error:nil].fileType isEqual:NSFileTypeRegular])
            return @"WinNeo.efi должен быть обычным файлом";
        if([fm contentsEqualAtPath:src andPath:out]) return @"OK · Эта версия уже установлена";
        backup=[out stringByAppendingFormat:@".%@.bak",NSUUID.UUID.UUIDString];
        if(![fm copyItemAtPath:out toPath:backup error:&err])return err.localizedDescription;
    }
    if(![data writeToFile:out options:NSDataWritingAtomic error:&err])return err.localizedDescription;
    if(![fm contentsEqualAtPath:src andPath:out])return @"Ошибка сверки после записи";
    return backup ? [@"OK · Резервная копия " stringByAppendingString:backup] : @"OK · WinNeo.efi скопирован и проверен";
}
int main(int argc,const char **argv){ @autoreleasepool {
    NSString *src=[NSBundle.mainBundle pathForResource:@"WinNeo" ofType:@"efi"];
    if(argc==3 && !strcmp(argv[1],"--stage")){
        NSString *msg=stage(@(argv[2]),src);
        puts(msg.UTF8String);
        return [msg hasPrefix:@"OK"]?0:1;
    }
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [NSApp activateIgnoringOtherApps:YES];
    NSAlert *a=[NSAlert new];
    a.messageText=@"WinNeo • Подготовка WinPE ARM64";
    NSNumber *space=[NSFileManager.defaultManager attributesOfFileSystemForPath:@"/" error:nil][NSFileSystemFreeSize];
    a.informativeText=[NSString stringWithFormat:@"Свободно на системном томе ≈ %.1f ГБ. Это не оценка доступного размера раздела.\n\nУстановщик копирует WinNeo.efi в папку media, созданную Windows ADK. При замене сохраняется копия.\n\nУстановка Windows на SSD недоступна. Требуются UEFI для J700, проверка WinPE и драйвер SSD. Разделы Mac не изменяются.",space.doubleValue/1e9];
    [a addButtonWithTitle:@"Выбрать папку media…"];
    [a addButtonWithTitle:@"Закрыть"];
    if([a runModal]!=NSAlertFirstButtonReturn)return 0;
    NSOpenPanel *panel=[NSOpenPanel openPanel];
    panel.canChooseDirectories=YES; panel.canChooseFiles=NO;
    panel.prompt=@"Установить WinNeo.efi";
    if([panel runModal]!=NSModalResponseOK)return 0;
    NSString *result=stage(panel.URL.path,src);
    NSAlert *done=[NSAlert new];
    done.messageText=[result hasPrefix:@"OK"]?@"Готово":@"Не удалось подготовить папку";
    done.informativeText=result;
    [done runModal];
    return 0;
}}
