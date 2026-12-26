/* Build a separate tree first. Expose EFI/BOOT only after all files verify.
   The GUI additionally requires an external FAT volume root. */
static NSString *copyPE(NSString *from,NSString *dest,NSString *loader){
    NSFileManager *fm=NSFileManager.defaultManager;
    NSError *err=nil;
    NSArray *roots=@[@"Boot",@"sources",@"EFI",@"WNTEST.LOG",@"WNPE.LOG",@"WinNeo.efi",@"bootmgr.efi"];
    if([[from stringByResolvingSymlinksInPath] hasPrefix:[dest stringByResolvingSymlinksInPath]] ||
       [[dest stringByResolvingSymlinksInPath] hasPrefix:[from stringByResolvingSymlinksInPath]])
        return @"Используйте отдельный источник и носитель.";
    for(NSString *name in roots)
        if([fm fileExistsAtPath:[dest stringByAppendingPathComponent:name]])
            return [@"Существующий файл или каталог не будет заменён — " stringByAppendingString:name];
    NSString *scratch=[dest stringByAppendingPathComponent:[@"WN-" stringByAppendingString:NSUUID.UUID.UUIDString]];
    if(![fm createDirectoryAtPath:scratch withIntermediateDirectories:NO attributes:nil error:&err])return err.localizedDescription;
    NSMutableArray *files=[NSMutableArray arrayWithObjects:@"sources/boot.wim",@"Boot/boot.sdi",@"bootmgr.efi",nil];
    NSString *ms=[from stringByAppendingPathComponent:@"EFI/Microsoft"];
    if(![fm fileExistsAtPath:ms])return @"Не найден EFI/Microsoft.";
    NSArray *children=[fm subpathsOfDirectoryAtPath:ms error:&err];
    if(!children)return err.localizedDescription;
    for(NSString *sub in children){
        NSString *type=[fm attributesOfItemAtPath:[ms stringByAppendingPathComponent:sub] error:nil].fileType;
        if([type isEqual:NSFileTypeDirectory])continue;
        if(![type isEqual:NSFileTypeRegular])return @"Неподдерживаемый тип файла в EFI/Microsoft.";
        if(![sub.lastPathComponent isEqual:@".DS_Store"])
            [files addObject:[@"EFI/Microsoft" stringByAppendingPathComponent:sub]];
    }
    for(NSString *rel in files){
        NSString *input=[from stringByAppendingPathComponent:rel];
        NSString *output=[scratch stringByAppendingPathComponent:rel];
        if(![[fm attributesOfItemAtPath:input error:nil].fileType isEqual:NSFileTypeRegular] ||
           ![[input stringByResolvingSymlinksInPath] hasPrefix:[[from stringByResolvingSymlinksInPath] stringByAppendingString:@"/"]])
            return [@"Недопустимый файл " stringByAppendingString:rel];
        if(![fm createDirectoryAtPath:output.stringByDeletingLastPathComponent withIntermediateDirectories:YES attributes:nil error:&err] ||
           ![fm copyItemAtPath:input toPath:output error:&err])return err.localizedDescription;
        if(![fm contentsEqualAtPath:input andPath:output])return [@"Ошибка сверки " stringByAppendingString:rel];
    }
    NSString *status=stage(scratch,loader);
    if(![status hasPrefix:@"OK"])return status;
    NSString *fallback=[scratch stringByAppendingPathComponent:@"EFI/Boot/BOOTAA64.EFI"];
    if(![fm createDirectoryAtPath:fallback.stringByDeletingLastPathComponent withIntermediateDirectories:YES attributes:nil error:&err] ||
       ![fm copyItemAtPath:loader toPath:fallback error:&err])return err.localizedDescription;
    if(![fm contentsEqualAtPath:loader andPath:fallback])return @"Ошибка сверки BOOTAA64.EFI.";
    for(NSString *name in @[@"Boot",@"sources",@"bootmgr.efi",@"WinNeo.efi",@"WNTEST.LOG",@"EFI"]){
        if(![fm moveItemAtPath:[scratch stringByAppendingPathComponent:name] toPath:[dest stringByAppendingPathComponent:name] error:&err])
            return err.localizedDescription;
    }
    rmdir(scratch.fileSystemRepresentation);
    return @"OK · Файлы сверены. Нужна совместимая UEFI J700. Автозагрузка Mac не изменена.";
}
