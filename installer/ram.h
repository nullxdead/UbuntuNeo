/* Only accepts the built-in unsigned lld-link template. Append a mapped
   read-only PE section, never an overlay (firmware may discard overlays). */
static uint32_t field32(uint8_t *p){
    uint32_t x;memcpy(&x,p,4);return x;
}
static void store32(uint8_t *p,uint32_t x){memcpy(p,&x,4);}
static NSString *packRam(NSString *base,NSString *fat,NSString *dest){
    NSMutableData *stub=[NSMutableData dataWithContentsOfFile:base];
    NSData *disk=[NSData dataWithContentsOfFile:fat options:NSDataReadingMappedIfSafe error:nil];
    if(stub.length<1024||stub.length>1048576||stub.length%512||disk.length<512)
        return @"Неверный шаблон или FAT32";
    uint8_t *p=stub.mutableBytes;
    NSUInteger at=field32(p+60);
    if(at>stub.length-264||memcmp(p+at,"PE\0\0\x64\xaa",6))return @"Неверный заголовок PE";
    uint8_t *pe=p+at;
    unsigned count=field32(pe+4)>>16;
    NSUInteger section=at+24+(field32(pe+20)&65535)+40*count;
    if(count<1||count>=96||field32(pe+56)!=4096||field32(pe+60)!=512||
       section+40>field32(pe+84)||field32(pe+84)>stub.length||field32(pe+168))
        return @"Шаблон EFI не поддерживает добавление секции";
    const uint8_t *d=disk.bytes;
    uint64_t length=(uint64_t)field32((uint8_t*)d+32)*512;
    if(length<64*1024*1024||length>1024ULL*1024*1024||length>disk.length||
       d[11]||d[12]!=2||d[16]!=2||d[510]!=0x55||d[511]!=0xaa||memcmp(d+82,"FAT32",5))
        return @"Не найден том FAT32";
    uint32_t rva=field32(pe+80);
    if(rva%4096||rva>0x1000000)return @"Недопустимый RVA";
    uint8_t *s=p+section;
    memset(s,0,40);memcpy(s,".wnram",6);
    store32(s+8,length);store32(s+12,rva);
    store32(s+16,length);store32(s+20,stub.length);store32(s+36,0x40000040);
    pe[6]=count+1;pe[7]=0;
    store32(pe+32,field32(pe+32)+length);
    store32(pe+80,(rva+length+4095)&~4095U);
    store32(pe+88,0);
    int fd=open(dest.fileSystemRepresentation,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
    if(fd<0)return @"Нужен новый файл с доступом на запись";
    BOOL ok=write(fd,stub.bytes,stub.length)==(ssize_t)stub.length;
    for(uint64_t i=0;ok&&i<length;i+=1048576){
        size_t n=MIN(length-i,1048576);
        ok=write(fd,d+i,n)==(ssize_t)n;
    }
    if(fsync(fd))ok=NO;
    if(close(fd))ok=NO;
    NSData *check=ok?[NSData dataWithContentsOfFile:dest options:NSDataReadingMappedIfSafe error:nil]:nil;
    if(check.length!=stub.length+length||memcmp(check.bytes,stub.bytes,stub.length)||
       memcmp((const uint8_t*)check.bytes+stub.length,d,length))
        return @"Ошибка записи или сверки. Не запускайте этот файл.";
    return @"OK · Собран WinNeoRAM.efi. Требуются ARM64 UEFI, RAM Disk Protocol, FAT и ACPI. Автозагрузка Mac не изменена.";
}
static NSString *buildRam(NSString *source,NSString *dest,NSString *base,NSString *loader,BOOL raw){
    NSFileManager *fm=NSFileManager.defaultManager;
    if([fm fileExistsAtPath:dest])return @"Выходной файл уже существует. Выберите другую папку.";
    NSString *msg=validateMedia(source);
    if(msg)return msg;
    NSString *tmp=[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
    NSError *err=nil;
    if(![fm createDirectoryAtPath:tmp withIntermediateDirectories:NO attributes:nil error:&err])return err.localizedDescription;
    NSString *fat=[tmp stringByAppendingPathComponent:@"WinNeo.dmg"];
    NSString *tree=[tmp stringByAppendingPathComponent:@"media"];
    @try{
        if(raw){
            if(![fm createDirectoryAtPath:tree withIntermediateDirectories:NO attributes:nil error:&err])return err.localizedDescription;
            NSString *copied=copyPE(source,tree,loader);
            if(![copied hasPrefix:@"OK"])return copied;
            source=tree;
        }
        NSTask *t=[NSTask new];
        t.executableURL=[NSURL fileURLWithPath:@"/usr/bin/hdiutil"];
        t.arguments=@[@"create",@"-size",@"416m",@"-layout",@"NONE",@"-fs",@"MS-DOS FAT32",@"-volname",@"WNRAM",@"-srcfolder",source,@"-format",@"UDRW",fat];
        t.standardOutput=NSFileHandle.fileHandleWithNullDevice;
        if(![t launchAndReturnError:&err])return err.localizedDescription;
        [t waitUntilExit];
        if(t.terminationStatus)return @"Не удалось создать FAT32. Нужна отдельная папка media до 400 МиБ и свободное место.";
        if(raw){
            NSData * __attribute__((objc_precise_lifetime)) d=[NSData dataWithContentsOfFile:fat options:NSDataReadingMappedIfSafe error:&err];
            if(d.length<512)return @"Ошибка записи FAT32";
            NSUInteger length=(NSUInteger)field32((uint8_t*)d.bytes+32)*512;
            if(length!=416ULL*1048576||length>d.length)return @"Неверный размер FAT32";
            NSData *view=[NSData dataWithBytesNoCopy:(void*)d.bytes length:length freeWhenDone:NO];
            if(![view writeToFile:dest options:NSDataWritingWithoutOverwriting error:&err])return err.localizedDescription;
            NSData *check=[NSData dataWithContentsOfFile:dest options:NSDataReadingMappedIfSafe error:&err];
            if(![view isEqualToData:check])return @"Образ не прошёл сверку";
            return @"OK · WinNeo.img проверен. Для теста нужен U-Boot с blkmap и совместимая ACPI. На физический диск образ не записывать.";
        }
        return packRam(base,fat,dest);
    } @finally {
        [fm removeItemAtPath:fat error:nil];
        if(raw)[fm removeItemAtPath:tree error:nil];
        rmdir(tmp.fileSystemRepresentation);
    }
}
