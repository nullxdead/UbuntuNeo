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
    NSArray *types=@[@"Apple_APFS_ISC",@"Apple_APFS",@"Apple_APFS_Recovery"];
    if(p.count!=types.count)return NO;
    for(NSUInteger i=0;i<p.count;i++)
        if(![types[i] isEqual:p[i][@"Content"]] || ![p[i][@"Size"] unsignedLongLongValue])return NO;
    return YES;
}
static NSString *migrationPlan(void){
    NSArray *disks=inventory(@[@"list",@"-plist",@"internal",@"physical"])[@"AllDisksAndPartitions"];
    NSString *stop=@"Не удалось подтвердить разметку macOS и Recovery. Изменений нет.";
    if(disks.count!=1)return stop;
    NSDictionary *disk=disks[0];
    NSArray *parts=disk[@"Partitions"];
    if(![disk[@"Content"] isEqual:@"GUID_partition_scheme"]||!candidate(parts))return stop;
    NSDictionary *root=inventory(@[@"info",@"-plist",@"/"]);
    NSArray *stores=root[@"APFSPhysicalStores"];
    if(stores.count!=1||![stores[0][@"APFSPhysicalStore"] isEqual:parts[1][@"DeviceIdentifier"]])return stop;
    uint64_t size=[disk[@"Size"] unsignedLongLongValue],remaining=size;
    for(NSDictionary *part in parts){
        uint64_t len=[part[@"Size"] unsignedLongLongValue];
        if(len>remaining)return stop;
        remaining-=len;
    }
    uint64_t free=[root[@"APFSContainerFree"] unsignedLongLongValue];
    if(!size||!root[@"APFSContainerFree"]||free>[parts[1][@"Size"] unsignedLongLongValue])return stop;
    return [NSString stringWithFormat:@"SSD %.1f ГБ · Внутри APFS свободно %.1f ГБ. %@ Разделы macOS и Recovery сохранены.",size/1e9,free/1e9,
        remaining<64000000000ULL?@"Отдельного места для Windows пока нет.":@"Нужна проверка непрерывного свободного места."];
}
const char *diskSummary(void){
    return strdup(migrationPlan().UTF8String);
}
