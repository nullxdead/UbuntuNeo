import SwiftUI
import CryptoKit

@_silgen_name("checkKit") func checkKit(_ path: UnsafePointer<CChar>) -> Int32
@_silgen_name("checkMac") func checkMac() -> Int32
@_silgen_name("makeKit") func makeKit(_ src: UnsafePointer<CChar>, _ dst: UnsafePointer<CChar>) -> Int32
struct Issue: LocalizedError {
    let message:String
    init(_ s:String){ message=s }
    var errorDescription:String? { message }
}
enum Kit {
    static let fm=FileManager.default
    static let home=Bundle.main.bundleURL.deletingLastPathComponent()
    static let output=home.appendingPathComponent("WinNeo-alpha5")
    static let files=["WinNeoLite.efi","WinNeoDisk.efi"]
    static func prepare(_ selection:URL?) async throws -> URL {
        guard checkMac()==1 else { throw Issue("Не удалось подтвердить модель MacBook Neo. Подготовка остановлена.") }
        let img="WinNeo.img"
        let dest=output.appendingPathComponent(img)
        guard let manifest=Bundle.main.url(forResource:"hashes",withExtension:"json") else {throw Issue("Повреждено приложение WinNeo.")}
        let expected=try JSONDecoder().decode([String:String].self,from:Data(contentsOf:manifest))
        func matches(_ u:URL)->Bool {
            guard let d=try? Data(contentsOf:u),d.count<1048576 else{return false}
            return SHA256.hash(data:d).map{String(format:"%02x",$0)}.joined()==expected[u.lastPathComponent]
        }
        if selection==nil && files.allSatisfy({matches(output.appendingPathComponent($0))}) && checkKit(dest.path)==1 {return output}
        let sources=[home.appendingPathComponent("WinNeo-alpha4/WinNeo.img"),home.appendingPathComponent(img),home.appendingPathComponent("WinNeo-PE-ARM64/media")]
        guard let source=selection ?? sources.first(where:{fm.fileExists(atPath:$0.path)}) else {
            throw Issue("Выберите свой WinNeo.img или папку media из Windows PE ARM64. Лицензионные файлы Microsoft в комплект не входят.")
        }
        let temp=home.appendingPathComponent(".WinNeo-"+UUID().uuidString)
        try fm.createDirectory(at:temp,withIntermediateDirectories:false)
        defer {try? fm.removeItem(at:temp)}
        let target=temp.appendingPathComponent(img)
        if try source.resourceValues(forKeys:[.isDirectoryKey]).isDirectory==true {
            guard makeKit(source.path,target.path)==1 else {throw Issue("Не удалось собрать образ. Проверьте папку media ARM64 и свободное место.")}
        } else {
            guard checkKit(source.path)==1 else {throw Issue("В образе не найдены все файлы запуска Windows PE ARM64. Выберите другой образ.")}
            try fm.copyItem(at:source,to:target)
        }
        guard checkKit(target.path)==1 else {throw Issue("Копия образа не прошла проверку.")}
        for name in files {
            let local=Bundle.main.resourceURL!.appendingPathComponent(name)
            let to=temp.appendingPathComponent(name)
            if matches(local){try fm.copyItem(at:local,to:to)}
            else {
                let url=URL(string:"https://github.com/nullxdead/WinNeo/releases/download/v0.2.0-alpha.5/"+name)!
                let (file,response)=try await URLSession.shared.download(from:url)
                guard (response as? HTTPURLResponse)?.statusCode==200 else {throw Issue("Не удалось получить компонент WinNeo. Проверьте подключение.")}
                try fm.copyItem(at:file,to:to)
            }
            guard matches(to) else {throw Issue("Не удалось подтвердить подлинность файла "+name)}
        }
        let folder=fm.fileExists(atPath:output.path) ? home.appendingPathComponent("WinNeo-"+UUID().uuidString.prefix(8)) : output
        try fm.moveItem(at:temp,to:folder)
        return folder
    }
}
class DiskState: ObservableObject {
    @Published var text="Проверяем разметку…"
    func update() async {
        text=await Task.detached {
            guard let p=diskSummary() else{return "Разметка недоступна"}
            defer {free(p)}
            return String(cString:p)
        }.value
    }
}
class Model: ObservableObject {
    @Published var busy=false
    @Published var folder:URL?
    @Published var problem:String?
    @Published var source:URL?
 }
@_silgen_name("diskSummary") func diskSummary()->UnsafeMutablePointer<CChar>?
struct Wizard: View {
    @StateObject private var iso=ISOJob()
    @StateObject private var disk=DiskState()
    @StateObject private var model=Model()
    func prepare(){
        model.busy=true;model.problem=nil
        Task {
            do { model.folder=try await Kit.prepare(model.source) }
            catch {model.problem=error.localizedDescription}
            model.busy=false
        }
    }
    func row(_ icon:String,_ name:String,_ detail:String,_ complete:Bool=false)->some View{
        HStack(spacing:16){
            Image(systemName:icon).font(.title2).foregroundStyle(Color.blue).frame(width:34)
            VStack(alignment:.leading,spacing:5){
                Text(name).font(.headline)
                Text(detail).foregroundStyle(.secondary).fixedSize(horizontal:false,vertical:true)
            }
            Spacer()
            if complete {Image(systemName:"checkmark.circle.fill").foregroundStyle(.green)}
        }.padding(17).background(.regularMaterial,in:RoundedRectangle(cornerRadius:13))
    }
    var body:some View {
        VStack(alignment:.leading,spacing:17){
            Label("WinNeo",systemImage:"square.grid.2x2.fill").font(.headline).foregroundStyle(.blue)
            Text(model.folder == nil ? "Подготовка Windows 11" : "Файлы готовы к проверке").font(.system(size:29,weight:.semibold))
            Text("Экспериментальная версия для MacBook Neo. Разделы диска и запуск macOS останутся без изменений.").fixedSize(horizontal:false,vertical:true)
            HStack {
                VStack(alignment:.leading,spacing:5){
                    Text("Windows 11 ARM64 · 26H2").font(.headline)
                    Text(iso.status.isEmpty ? "Русский · 8,49 ГБ · ISO Microsoft" : iso.status).fixedSize(horizontal:false,vertical:true)
                    if let fraction=iso.progress { ProgressView(value:fraction).frame(maxWidth:320) }
                    Link("Сайт Microsoft",destination:MicrosoftISO.page)
                }
                Spacer()
                if iso.active {ProgressView().controlSize(.small);Button(CommandLine.arguments.contains("--watch-iso") ? "Скрыть" : "Отменить"){iso.cancel()}}
                else if let url=iso.result {Button("Показать ISO"){NSWorkspace.shared.activateFileViewerSelecting([url])}}
                else {Button("Скачать ISO"){iso.begin()}.buttonStyle(.borderedProminent)}
            }.padding(16).background(.regularMaterial,in:RoundedRectangle(cornerRadius:13))
            row("laptopcomputer","Проверка Mac",model.folder == nil ? "Определим модель и совместимость оборудования." : "MacBook Neo распознан.",model.folder != nil)
            row("arrow.down.circle","Среда запуска",model.folder != nil ? "Образ Windows PE и два компонента WinNeo проверены." : model.source?.lastPathComponent ?? "Найдём Windows PE рядом с приложением. При необходимости скачаем компоненты WinNeo с GitHub.",model.folder != nil)
            row("lock","Установка на диск недоступна",disk.text).task {await disk.update()}
            if let issue=model.problem {Text(issue).foregroundStyle(.red).fixedSize(horizontal:false,vertical:true).textSelection(.enabled)}
            HStack {
                if model.busy { ProgressView().controlSize(.small);Text("Подготовка файлов…") }
                else if let dir=model.folder {Button("Показать в Finder"){NSWorkspace.shared.open(dir)}.buttonStyle(.borderedProminent)}
                else {
                    Button("Подготовить автоматически",action:prepare).buttonStyle(.borderedProminent).keyboardShortcut(.defaultAction)
                    Button("Выбрать источник…"){
                        let p=NSOpenPanel();p.canChooseDirectories=true;p.canChooseFiles=true
                        if p.runModal() == .OK {model.source=p.url;model.problem=nil}
                    }
                }
            }.controlSize(.large)
        }.onAppear {
            if CommandLine.arguments.count==3 && CommandLine.arguments[1]=="--watch-iso" {
                iso.begin(browserFile:URL(fileURLWithPath:CommandLine.arguments[2]))
            }
        }.padding(27).frame(width:620).background(LinearGradient(colors:[.blue.opacity(0.14),.cyan.opacity(0.04),.purple.opacity(0.08)],startPoint:.topLeading,endPoint:.bottomTrailing))
    }
}
@MainActor @_cdecl("startWizard") public func startWizard(){
    if CommandLine.arguments.contains("--iso-link-test") {
        _ = NSApplication.shared
        Task {
            do {print(try await ISOJob().request().lastPathComponent);exit(0)}
            catch {print(error.localizedDescription);exit(1)}
        }
        NSApp.run()
        return
    }
    if CommandLine.arguments.contains("--auto") {
        Task {
            do { print(try await Kit.prepare(nil).path); exit(0) }
            catch { print(error.localizedDescription); exit(1) }
        }
        dispatchMain()
    }
    let app=NSApplication.shared
    app.setActivationPolicy(.regular)
    let w=NSWindow(contentViewController:NSHostingController(rootView:Wizard()))
    w.title="WinNeo";w.styleMask=[.titled,.closable,.miniaturizable];w.isReleasedWhenClosed=false
    w.setContentSize(w.contentView!.fittingSize)
    #if PREVIEW
    let v=w.contentView!
    w.setContentSize(v.fittingSize)
    v.layoutSubtreeIfNeeded()
    let rep=v.bitmapImageRepForCachingDisplay(in:v.bounds)!
    v.cacheDisplay(in:v.bounds,to:rep)
    try! rep.representation(using:.png,properties:[:])!.write(to:URL(fileURLWithPath:"build/window.png"))
    return
    #endif
    w.center();w.makeKeyAndOrderFront(nil);app.activate(ignoringOtherApps:true)
    _ = NotificationCenter.default.addObserver(forName:NSWindow.willCloseNotification,object:w,queue:.main){_ in NSApp.terminate(nil)}
    app.run()
}
