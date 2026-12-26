#import <IOKit/IOKitLib.h>
#import <sys/sysctl.h>
#import <sys/mount.h>
#import <unistd.h>
static NSData *prop(const char *path,CFStringRef key){
    io_registry_entry_t e=IORegistryEntryFromPath(kIOMainPortDefault,path);
    if(!e)return nil;
    id obj=CFBridgingRelease(IORegistryEntryCreateCFProperty(e,key,kCFAllocatorDefault,0));
    IOObjectRelease(e);
    return [obj isKindOfClass:NSData.class]?obj:nil;
}
static uint64_t number(NSData *data){
    uint64_t x=0;
    if(data.length==4||data.length==8)memcpy(&x,data.bytes,data.length);
    return x;
}
static NSString *hardware(void){
    char model[64]={0};size_t n=sizeof model;
    uint64_t hz=0;size_t z=sizeof hz;
    if(sysctlbyname("hw.model",model,&n,NULL,0)||sysctlbyname("hw.tbfrequency",&hz,&z,NULL,0))
        return @"H00 · Ошибка sysctl";
    NSData *compat=prop("IODeviceTree:/arm-io/aic",CFSTR("compatible"));
    NSData *ranges=prop("IODeviceTree:/arm-io",CFSTR("ranges"));
    NSData *reg=prop("IODeviceTree:/arm-io/aic",CFSTR("reg"));
    uint64_t dram=number(prop("IODeviceTree:/chosen",CFSTR("dram-base")));
    uint64_t bytes=number(prop("IODeviceTree:/chosen",CFSTR("dram-size")));
    if(strcmp(model,"Mac17,5") || compat.length<6 || memcmp(compat.bytes,"aic,3",6))
        return @"H01 · Не подтверждены Mac17,5 и AIC3";
    if(reg.length<16||ranges.length%24)return @"H02 · Не удалось прочитать reg/ranges";
    uint64_t pair[2],base=0,matches=0;
    memcpy(pair,reg.bytes,16);
    for(NSUInteger i=0;i<ranges.length;i+=24){
        uint64_t r[3];memcpy(r,(const char*)ranges.bytes+i,24);
        uint64_t delta=pair[0]-r[0];
        if(pair[0]>=r[0]&&delta<r[2]&&pair[1]<=r[2]-delta&&delta<=UINT64_MAX-r[1]){
            base=r[1]+delta;matches++;
        }
    }
    BOOL good=matches==1&&base==0x301000000ULL&&pair[1]==0x1cc000&&hz==24000000&&dram==(1ULL<<40)&&bytes==(8ULL<<30);
    return [NSString stringWithFormat:@"%@\nMac17,5 · AIC3 0x%llx + 0x%llx\nDRAM 0x%llx + 0x%llx · %llu Гц\nПроверены данные macOS. Запуск EFI не проверен.",good?@"H03 · Профиль J700 подтверждён":@"H04 · Расхождение с профилем J700",base,pair[1],dram,bytes,hz];
}
static NSString *report(NSString *dir){
    NSString *path=[dir stringByAppendingPathComponent:@"WNTEST.LOG"];
    NSDictionary *a=[NSFileManager.defaultManager attributesOfItemAtPath:path error:nil];
    if(![a.fileType isEqual:NSFileTypeRegular]||a.fileSize>65536)return @"Нет корректного WNTEST.LOG";
    NSString *s=[NSString stringWithContentsOfFile:path encoding:NSASCIIStringEncoding error:nil];
    if([s hasPrefix:@"WNTEST2"])return @"Нет отметки запуска UEFI. Проверьте, видит ли прошивка внешний носитель.";
    if(![s hasPrefix:@"WNUSED2\n"])return @"Неизвестный формат журнала";
    NSString *last=@"";
    for(NSString *line in [s componentsSeparatedByCharactersInSet:NSCharacterSet.newlineCharacterSet])
        if([line containsString:@"0x"])last=line;
    NSString *reason=@"Сбой до первой записи UEFI";
    if(last.length)reason=@"Последняя зарегистрированная стадия";
    if([last hasPrefix:@"F01"])reason=@"Проверка J700 и AIC3 по Device Tree";
    if([last hasPrefix:@"U01"])reason=@"Проверка ACPI. Загрузка Windows не подтверждена.";
    if([last hasPrefix:@"M0"]){
        reason=@"Не пройдена проверка файлов WinPE";
        for(NSString *line in [s componentsSeparatedByCharactersInSet:NSCharacterSet.newlineCharacterSet])
            if([line hasPrefix:@"M0"] && ![line hasSuffix:@"0x0000000000000000"]){
                reason=[@"Ошибка проверки — " stringByAppendingString:line];break;
            }
    }
    if([last hasPrefix:@"U06"])reason=@"Загрузка файла bootmgfw.efi";
    if([last hasPrefix:@"U07"])reason=@"Вызов StartImage. Запуск ядра не подтверждён.";
    if([last hasPrefix:@"U07 calling StartImage 0x0000000000000000"]){
        NSString *pe=[dir stringByAppendingPathComponent:@"WNPE.LOG"];
        NSDictionary *info=[NSFileManager.defaultManager attributesOfItemAtPath:pe error:nil];
        if([info.fileType isEqual:NSFileTypeRegular] && info.fileSize<128 &&
           [info.fileModificationDate compare:a.fileModificationDate]!=NSOrderedAscending &&
           [[NSString stringWithContentsOfFile:pe encoding:NSASCIIStringEncoding error:nil]
             isEqual:@"WinNeo PE04 ARM64 MiniNT\r\n"])
            reason=@"PE04 · Найдена отметка WinPE ARM64. Сверьте с экраном устройства. Разметка заблокирована.";
    }
    if([last hasPrefix:@"U08"])reason=@"Boot Manager вернул управление";
    if([last hasPrefix:@"D01"])reason=@"Проверка UEFI и ACPI завершена без запуска Windows";
    return [NSString stringWithFormat:@"%@\n%@",reason,s];
}
static NSString *prepare(NSString *dir,NSString *src,BOOL remove){
    NSFileManager *fm=NSFileManager.defaultManager;
    NSString *efi=[dir stringByAppendingPathComponent:@"EFI/BOOT/BOOTAA64.EFI"];
    NSString *log=[dir stringByAppendingPathComponent:@"WNTEST.LOG"];
    NSError *error=nil;
    if(remove){
        if(![fm contentsEqualAtPath:src andPath:efi])return @"Отказ. Файл отличается от встроенного Probe.efi.";
        if(![fm removeItemAtPath:efi error:&error])return error.localizedDescription;
        // rmdir only removes empty directories, never other boot files.
        rmdir(efi.stringByDeletingLastPathComponent.fileSystemRepresentation);
        rmdir(efi.stringByDeletingLastPathComponent.stringByDeletingLastPathComponent.fileSystemRepresentation);
        return @"OK · Диагностический EFI удалён. WNTEST.LOG сохранён.";
    }
    if([fm fileExistsAtPath:[dir stringByAppendingPathComponent:@"EFI"]]||[fm fileExistsAtPath:log])
        return @"Нужен отдельный носитель без каталога EFI и WNTEST.LOG. Существующие файлы сохранены.";
    if(![@"WNTEST2P" writeToFile:log atomically:YES encoding:NSASCIIStringEncoding error:&error])return error.localizedDescription;
    if(![fm createDirectoryAtPath:efi.stringByDeletingLastPathComponent withIntermediateDirectories:YES attributes:nil error:&error]||
       ![fm copyItemAtPath:src toPath:efi error:&error]){
        [fm removeItemAtPath:log error:nil];
        return error.localizedDescription;
    }
    if(![fm contentsEqualAtPath:src andPath:efi])return @"Ошибка сверки EFI. Не загружайте носитель.";
    return @"OK · Одноразовый тест подготовлен. Требуется существующая UEFI с выбором внешнего USB. Apple Startup Options напрямую этот EFI не запускает.";
}
static BOOL external(NSURL *url){
    NSNumber *internal=nil,*local=nil;
    struct statfs fs;
    return [url getResourceValue:&internal forKey:NSURLVolumeIsInternalKey error:nil]&&internal&&!internal.boolValue&&
        [url getResourceValue:&local forKey:NSURLVolumeIsLocalKey error:nil]&&local.boolValue&&
        !statfs(url.fileSystemRepresentation,&fs)&&!strcmp(fs.f_fstypename,"msdos")&&
        [url.path isEqualToString:@(fs.f_mntonname)]&&[url.path hasPrefix:@"/Volumes/"];
}
