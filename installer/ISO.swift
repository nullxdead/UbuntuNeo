import WebKit
import SwiftUI
import CryptoKit

enum MicrosoftISO {
    static let page=URL(string:"https://www.microsoft.com/en-us/software-download/windows11arm64")!
    static let filename="Windows11_Client_arm64_ru-ru_26300_9457.iso"
    static let hash="311879b09b0a990082bf4e47a1533bf994bc5379d9a41e4d386e5202df2719a1"
    static let bytes:Int64=8487176192
    static func allowed(_ url:URL)->Bool {
        url.scheme=="https" && url.host=="software.download.prss.microsoft.com" &&
        url.user==nil && url.password==nil && url.port==nil && url.path=="/dbazure/"+filename
    }
    static func verify(_ file:URL, update:(Double)->Void={_ in})throws {
        let h=try FileHandle(forReadingFrom:file)
        defer {try? h.close()}
        guard try h.seekToEnd()==bytes else {throw Issue("Неполный файл ISO. Ожидается 8,49 ГБ.")}
        try h.seek(toOffset:0)
        var digest=SHA256(), total:Int64=0
        while let chunk=try h.read(upToCount:4*1024*1024),!chunk.isEmpty {
            try Task.checkCancellation()
            digest.update(data:chunk)
            total+=Int64(chunk.count)
            if total%(64*1024*1024)==0 {update(Double(total)/Double(bytes))}
        }
        guard digest.finalize().map({String(format:"%02x",$0)}).joined()==hash else {
            throw Issue("SHA-256 не совпадает с данными Microsoft. Не используйте этот образ.")
        }
    }
    static let choose="""
    (() => {
      if (location.origin!=='https://www.microsoft.com') return 'stop';
      const id=x=>document.getElementById(x);
      const select=(s,re,b)=>{
        if (!s || !b || !b.getClientRects().length || b.disabled || b.dataset.winneo) return;
        const o=Array.from(s.options).find(x=>re.test(x.text.trim()));
        if (!o) return;
        s.value=o.value; s.dispatchEvent(new Event('change',{bubbles:true}));
        b.dataset.winneo='1'; b.click();
      };
      const a=Array.from(document.links).find(x=>x.pathname.endsWith('.iso'));
      if(a) return a.href;
      select(id('product-edition'),/Windows 11 .*Arm64/i,id('submit-product-edition'));
      select(id('product-languages'),/^Russian$/,id('submit-sku'));
      return '';
    })()
    """
}

struct Rate {
    var last:Int64=0
    var time=ProcessInfo.processInfo.systemUptime
    mutating func sample(_ bytes:Int64, now:Double=ProcessInfo.processInfo.systemUptime)->String? {
        let dt=now-time
        guard dt>=0.5 else{return nil}
        let speed=Double(max(0,bytes-last))/dt
        time=now;last=bytes
        return String(format:"%.1f %% · %.2f из 8,49 ГБ · %.2f МБ/с",100*Double(bytes)/Double(MicrosoftISO.bytes),Double(bytes)/1e9,speed/1e6)
    }
}
final class NoRedirect:NSObject,URLSessionDownloadDelegate, @unchecked Sendable {
    let update:@Sendable (Int64,String)->Void
    private var rate=Rate()
    init(update:@escaping @Sendable (Int64,String)->Void){self.update=update}
    func urlSession(_ session:URLSession,downloadTask:URLSessionDownloadTask,didFinishDownloadingTo location:URL){}
    func urlSession(_ session:URLSession,downloadTask:URLSessionDownloadTask,didWriteData bytesWritten:Int64,totalBytesWritten:Int64,totalBytesExpectedToWrite:Int64){
        if totalBytesWritten>MicrosoftISO.bytes { downloadTask.cancel();return }
        if let text=rate.sample(totalBytesWritten) {update(totalBytesWritten,text)}
    }
    func urlSession(_ session:URLSession,task:URLSessionTask,willPerformHTTPRedirection response:HTTPURLResponse,newRequest request:URLRequest,completionHandler:@escaping (URLRequest?)->Void){
        completionHandler(nil)
    }
}

@MainActor final class ISOJob:ObservableObject {
    @Published var status=""
    @Published var progress:Double?
    @Published var active=false
    @Published var result:URL?
    private var task:Task<Void,Never>?
    private var web:WKWebView?
    func cancel(){task?.cancel();web?.stopLoading()}
    func request() async throws -> URL {
        let browser=WKWebView()
        web=browser
        defer {web=nil}
        browser.load(URLRequest(url:MicrosoftISO.page))
        for _ in 0..<90 {
            try await Task.sleep(nanoseconds:1_000_000_000)
            guard browser.url?.host=="www.microsoft.com",!browser.isLoading else {continue}
            if let value=try await browser.evaluateJavaScript(MicrosoftISO.choose) as? String,!value.isEmpty {
                guard let url=URL(string:value),MicrosoftISO.allowed(url) else {
                    throw Issue("Microsoft изменила выпуск или ссылку. Нужна новая проверенная сумма.")
                }
                return url
            }
        }
        throw Issue("Microsoft не выдала ссылку. Откройте сайт Microsoft и выберите Arm64 → Russian.")
    }
    func report(_ n:Int64,_ value:String){
        progress=min(1,Double(n)/Double(MicrosoftISO.bytes))
        status=value
    }
    func begin(browserFile:URL?=nil){
        guard !active else{return}
        active=true
        task=Task { [self] in
            defer {active=false;task=nil;progress=nil}
            do {
                let dest=Kit.home.appendingPathComponent(MicrosoftISO.filename)
                let downloads=FileManager.default.urls(for:.downloadsDirectory,in:.userDomainMask)[0].appendingPathComponent(MicrosoftISO.filename)
                if let browserFile {
                    var rate=Rate(last:Int64((try? browserFile.resourceValues(forKeys:[.fileSizeKey]).fileSize) ?? 0))
                    status="Загрузка в браузере…"
                    while let size=try? browserFile.resourceValues(forKeys:[.fileSizeKey]).fileSize {
                        try await Task.sleep(nanoseconds:1_000_000_000)
                        if let text=rate.sample(Int64(size)){report(Int64(size),text)}
                    }
                    guard FileManager.default.fileExists(atPath:downloads.path) else {throw Issue("Браузер не завершил загрузку. Проверьте папку «Загрузки».")}
                }
                let existing=[dest,downloads].first{FileManager.default.fileExists(atPath:$0.path)}
                let file:URL
                if let existing {file=existing}
                else {
                    let free=try Kit.home.resourceValues(forKeys:[.volumeAvailableCapacityKey]).volumeAvailableCapacity ?? 0
                    guard free>MicrosoftISO.bytes else {throw Issue("Для загрузки нужно 8,49 ГБ свободного места.")}
                    status="Запрашиваем ссылку Microsoft…"
                    let url=try await request()
                    status="Скачиваем 8,49 ГБ с сервера Microsoft…"
                    let config=URLSessionConfiguration.ephemeral
                    config.timeoutIntervalForResource=86400
                    let delegate=NoRedirect { [weak self] n,text in
                        Task { @MainActor [weak self] in self?.report(n,text) }
                    }
                    let session=URLSession(configuration:config,delegate:delegate,delegateQueue:nil)
                    defer {session.finishTasksAndInvalidate()}
                    let (temp,response)=try await session.download(from:url)
                    guard (response as? HTTPURLResponse)?.statusCode==200 else {
                        try? FileManager.default.removeItem(at:temp)
                        throw Issue("Сервер Microsoft отклонил загрузку.")
                    }
                    file=temp
                }
                defer {if existing==nil {try? FileManager.default.removeItem(at:file)}}
                status="Сверяем SHA-256 с данными Microsoft…"
                progress=0
                let work=Task.detached { [weak self] in
                    try MicrosoftISO.verify(file){value in
                        Task { @MainActor [weak self] in self?.progress=value }
                    }
                }
                try await withTaskCancellationHandler(operation:{try await work.value},onCancel:{work.cancel()})
                try Task.checkCancellation()
                if existing==nil {try FileManager.default.moveItem(at:file,to:dest)}
                result=existing ?? dest
                status="Windows 11 ARM64 · Русский · SHA-256 совпадает"
            }catch{status=Task.isCancelled ? "Загрузка отменена" : error.localizedDescription}
        }
    }
}
