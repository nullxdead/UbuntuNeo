/* Inventory only. No disk modification, even if every prerequisite is met. */
static NSDictionary *inventory(NSArray *args){
    NSTask *t=[NSTask new];
    t.executableURL=[NSURL fileURLWithPath:@"/usr/sbin/diskutil"];
    t.arguments=args;
    NSPipe *pipe=[NSPipe pipe];
    t.standardOutput=pipe;
    t.standardError=NSFileHandle.fileHandleWithNullDevice;
    if(![t launchAndReturnError:nil])return nil;
    NSData *data=[pipe.fileHandleForReading readDataToEndOfFile];
    [t waitUntilExit];
    if(t.terminationStatus)return nil;
    id obj=[NSPropertyListSerialization propertyListWithData:data options:0 format:NULL error:nil];
    return [obj isKindOfClass:NSDictionary.class]?obj:nil;
}
static BOOL candidate(NSArray *p){
    NSArray *types=@[@"Apple_APFS_ISC",@"Apple_APFS",@"Apple_APFS",@"EFI",
                     @"Linux Filesystem",@"Linux Filesystem",@"Apple_APFS_Recovery"];
    if(p.count!=types.count || ![p[3][@"VolumeName"] isEqual:@"EFI - AUROR"])return NO;
    for(NSUInteger i=0;i<p.count;i++)if(![types[i] isEqual:p[i][@"Content"]])return NO;
    return [p[4][@"Size"] unsignedLongLongValue]==1073741824ULL &&
           [p[5][@"Size"] unsignedLongLongValue]==87563436032ULL;
}
static NSString *migrationPlan(void){
    NSArray *disks=inventory(@[@"list",@"-plist",@"internal",@"physical"])[@"AllDisksAndPartitions"];
    NSString *stop=@"Схема диска отличается от проверенной. Замена заблокирована.";
    if(disks.count!=1)return stop;
    NSDictionary *disk=disks[0];
    NSArray *parts=disk[@"Partitions"];
    if(!candidate(parts))return stop;
    uint64_t start=0,end=0;
    for(int i=4;i<=5;i++){
        NSString *identifier=parts[i][@"DeviceIdentifier"];
        if(!identifier.length)return stop;
        NSDictionary *d=inventory(@[@"info",@"-plist",identifier]);
        uint64_t off=[d[@"PartitionMapPartitionOffset"] unsignedLongLongValue];
        uint64_t length=[d[@"TotalSize"] unsignedLongLongValue];
        if(![d[@"Internal"] boolValue] || [d[@"WholeDisk"] boolValue] ||
           ![d[@"DeviceIdentifier"] isEqual:identifier] ||
           ![d[@"ParentWholeDisk"] isEqual:disk[@"DeviceIdentifier"]] ||
           ![d[@"Content"] isEqual:@"Linux Filesystem"] ||
           ![d[@"TotalSize"] isEqual:parts[i][@"Size"]] ||
           !off || off%4096 || length%4096 || length>UINT64_MAX-off ||
           off+length>[disk[@"Size"] unsignedLongLongValue] || (i==5 && off!=end))return stop;
        if(i==4)start=off;
        end=off+length;
    }
    return [NSString stringWithFormat:@"Два смежных раздела Linux · %.2f ГБ\nБайты [%llu, %llu)\n\nСохранить macOS, Recovery и данные. Весь диапазон Linux планируется под Windows. Заменить Aurora APFS и EFI можно только после проверки Windows.\n\nДо замены нужны подтверждения\n• WinPE на этом J700\n• драйвер SSD в Windows\n• чтение и запись на отдельном носителе\n• проверенная копия macOS\n• проверенный возврат к macOS\n• ваше окончательное согласие\n\nСейчас доступна только проверка. Запись на диск не выполняется.",(end-start)/1e9,start,end];
}
