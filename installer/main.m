#import <Cocoa/Cocoa.h>
#import "hardware.h"
#import "plan.h"
#import "media.h"
#include "../pecheck.h"
static int diskRead(void *ctx,WnOffset off,void *buf,unsigned n){
    return pread(*(int*)ctx,buf,n,off)==n;
}
static NSString *validateMedia(NSString *dir) {
    NSFileManager *fm=NSFileManager.defaultManager;
    NSArray *paths=@[@"sources/boot.wim",@"Boot/boot.sdi",@"EFI/Microsoft/Boot/BCD",@"EFI/Microsoft/Boot/bootmgfw.efi"];
    unsigned char buf[65536];
    for(unsigned i=0;i<4;i++){
        NSString *p=[dir stringByAppendingPathComponent:paths[i]];
        if(![[fm attributesOfItemAtPath:p error:nil].fileType isEqual:NSFileTypeRegular])
            return [@"Отсутствует файл " stringByAppendingString:paths[i]];
        int fd=open(p.fileSystemRepresentation,O_RDONLY|O_NOFOLLOW);
        if(fd<0)return [@"Ошибка чтения " stringByAppendingString:paths[i]];
        int ok=wn_check(i,diskRead,&fd,buf,sizeof buf);
        close(fd);
        if(!ok)return [@"Не пройдена проверка ARM64 WinPE ADK — " stringByAppendingString:paths[i]];
    }
    return nil;
}
static NSString *stage(NSString *dir, NSString *src) {
    NSFileManager *fm=NSFileManager.defaultManager;
    NSString *problem=validateMedia(dir);
    if(problem)return problem;
    NSString *log=[dir stringByAppendingPathComponent:@"WNTEST.LOG"];
    if([fm fileExistsAtPath:log])return @"Сохраните и переместите прежний WNTEST.LOG перед повторным тестом.";
    if([fm fileExistsAtPath:[dir stringByAppendingPathComponent:@"WNPE.LOG"]])return @"Переместите предыдущий WNPE.LOG в архив.";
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
#import "pe.h"
#import "ram.h"
#import "auto.h"
int main(int argc,const char **argv){ @autoreleasepool {
    NSString *src=[NSBundle.mainBundle pathForResource:@"WinNeo" ofType:@"efi"];
    NSString *base=[NSBundle.mainBundle pathForResource:@"RamBase" ofType:@"efi"];
    if(argc==4 && (!strcmp(argv[1],"--ram")||!strcmp(argv[1],"--raw"))){
        NSString *status=buildRam(@(argv[2]),@(argv[3]),base,src,!strcmp(argv[1],"--raw"));
        puts(status.UTF8String);return ![status hasPrefix:@"OK"];
    }
    if(argc==2 && !strcmp(argv[1],"--ans")){
        struct wn_ans_hw h={0};
        if(!ansProfile(&h))return 1;
        printf("ANS3=%llx+%llx ANS9=%llx+%llx SARTv%u=%llx+%llx IRQ=%u LSQ-fits=%d\n",
            h.nvmmu.base,h.nvmmu.size,h.nvme.base,h.nvme.size,h.sart_version,h.sart.base,h.sart.size,h.irq,wn_ans_lsq(&h));
        return 0;
    }
    if(argc==2 && !strcmp(argv[1],"--plan")){puts(migrationPlan().UTF8String);return 0;}
    if(argc==2 && !strcmp(argv[1],"--hardware")){puts(hardware().UTF8String);return 0;}
    if(argc==3 && !strcmp(argv[1],"--report")){puts(report(@(argv[2])).UTF8String);return 0;}
    if(argc==3 && !strcmp(argv[1],"--stage")){
        NSString *msg=stage(@(argv[2]),src);
        puts(msg.UTF8String);
        return [msg hasPrefix:@"OK"]?0:1;
    }
    if(argc==3&&!strcmp(argv[1],"--check-image"))return !checkKit(argv[2]);
#ifndef main
    extern void startWizard(void);
    if(argc==1||(argc==3&&!strcmp(argv[1],"--watch-iso"))||(argc==2&&(!strcmp(argv[1],"--auto")||!strcmp(argv[1],"--iso-link-test")))){startWizard();return 0;}
#endif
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
    a.informativeText=[profile stringByAppendingString:saved?@"\n\nДля RAM EFI выберите отдельную папку media и каталог сохранения. В образ войдёт всё содержимое media. Нужна совместимая UEFI. Перезагрузки нет.":err.localizedDescription];
    NSPopUpButton *ops=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(0,0,390,32) pullsDown:NO];
    [ops addItemsWithTitles:@[@"Подготовить тест USB…",@"Прочитать журнал…",@"Удалить тест с USB…",@"Папка WinPE…",@"Проверка SSD…",@"Тест внешнего FAT…",@"WinPE на внешний USB…",@"Собрать WinPE в RAM EFI…",@"Образ FAT32 для U-Boot…"]];
    [ops selectItemAtIndex:7];
    a.accessoryView=ops;
    [a addButtonWithTitle:@"Далее"];
    [a addButtonWithTitle:@"Закрыть"];
    if([a runModal]!=NSAlertFirstButtonReturn)return 0;
    NSInteger action=ops.indexOfSelectedItem;
    if(action==4){
        NSAlert *plan=[NSAlert new];
        plan.messageText=@"Разметка внутреннего SSD";
        plan.informativeText=migrationPlan();
        [plan addButtonWithTitle:@"Закрыть"];
        [plan runModal];
        return 0;
    }
    if(action<0||action>=9)return 0;
    NSString *source=nil;
    if(action>=6){
        NSOpenPanel *pick=[NSOpenPanel openPanel];
        pick.canChooseDirectories=YES;pick.canChooseFiles=NO;
        pick.prompt=@"Выбрать папку media";
        if([pick runModal]!=NSModalResponseOK)return 0;
        source=pick.URL.path;
    }
    NSOpenPanel *panel=[NSOpenPanel openPanel];
    panel.canChooseDirectories=YES;panel.canChooseFiles=NO;
    panel.prompt=@[@"Записать тестовые файлы",@"Проверить журнал",@"Удалить Probe.efi",@"Добавить WinNeo.efi",@"",@"Записать и сверить 8 МиБ",@"Скопировать WinPE на FAT",@"Сохранить WinNeoRAM.efi в папку",@"Сохранить WinNeo.img в папку"][action];
    if([panel runModal]!=NSModalResponseOK)return 0;
    NSString *dir=panel.URL.path;
    NSString *result;
    if(action==1)result=report(dir);
    else if(action==3)result=stage(dir,src);
    else if(action<7&&!external(panel.URL))result=@"Выберите корень внешнего FAT-тома. Внутренние диски исключены.";
    else if(action==5)result=mediaTest(dir);
    else if(action>=6){
        NSAlert *busy=[NSAlert new];
        busy.messageText=@"Копирование и проверка файлов WinPE…";
        busy.informativeText=@"Не извлекайте внешний носитель до завершения сверки.";
        NSProgressIndicator *bar=[[NSProgressIndicator alloc] initWithFrame:NSMakeRect(0,0,340,18)];
        bar.indeterminate=YES;
        busy.accessoryView=bar;
        [busy addButtonWithTitle:@"Проверка…"].enabled=NO;
        [bar startAnimation:nil];
        __block NSString *status=nil;
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
            @autoreleasepool {
                NSString *copied=action>=7?buildRam(source,[dir stringByAppendingPathComponent:action==7?@"WinNeoRAM.efi":@"WinNeo.img"],base,src,action==8):copyPE(source,dir,src);
                dispatch_async(dispatch_get_main_queue(),^{
                    status=copied;
                    [NSApp stopModal];
                });
            }
        });
        [busy runModal];
        result=status?:@"Сверка не завершена";
    }
    else result=prepare(dir,[NSBundle.mainBundle pathForResource:@"Probe" ofType:@"efi"],action==2);
    NSAlert *done=[NSAlert new];
    done.messageText=action==1?@"Журнал UEFI":([result hasPrefix:@"OK"]?@"Готово":@"Операция не завершена");
    done.informativeText=result;
    [done runModal];
    return 0;
}}
