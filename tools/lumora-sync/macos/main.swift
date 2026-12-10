// Lumora Sync.app – kleiner Starter für macOS.
//
// Startet lumora_sync_gui.py (liegt in Contents/Resources/Lumora Sync) mit einem vorhandenen
// Python 3, öffnet die Oberfläche im Browser und hält ein Dock-Symbol, über das man Lumora Sync
// wieder öffnet oder beendet. Die App ist signiert und notarisiert – anders als ein .command-Skript,
// bei dem macOS nach dem Download warnt.
//
// Bauen: tools/lumora-sync/macos/build_app.sh

import AppKit
import Darwin

let port = 8777
let appURL = URL(string: "http://127.0.0.1:\(port)/")!

// ---------------------------------------------------------------- Texte (de, en, es, fr, ja)

let lang: String = {
    for l in Locale.preferredLanguages {
        let p = String(l.prefix(2))
        if ["de", "en", "es", "fr", "ja"].contains(p) { return p }
    }
    return "en"
}()

let texts: [String: [String: String]] = [
    "open": ["de": "Im Browser öffnen", "en": "Open in Browser", "es": "Abrir en el navegador",
             "fr": "Ouvrir dans le navigateur", "ja": "ブラウザで開く"],
    "quit": ["de": "Lumora Sync beenden", "en": "Quit Lumora Sync", "es": "Salir de Lumora Sync",
             "fr": "Quitter Lumora Sync", "ja": "Lumora Syncを終了"],
    "about": ["de": "Über Lumora Sync", "en": "About Lumora Sync", "es": "Acerca de Lumora Sync",
              "fr": "À propos de Lumora Sync", "ja": "Lumora Syncについて"],
    "noPython": ["de": "Lumora Sync braucht Python 3", "en": "Lumora Sync needs Python 3",
                 "es": "Lumora Sync necesita Python 3", "fr": "Lumora Sync a besoin de Python 3",
                 "ja": "Lumora SyncにはPython 3が必要です"],
    "noPythonInfo": [
        "de": "Python 3 ist kostenlos. Lade es von python.org herunter, installiere es und öffne Lumora Sync danach erneut.",
        "en": "Python 3 is free. Download it from python.org, install it and then open Lumora Sync again.",
        "es": "Python 3 es gratuito. Descárgalo de python.org, instálalo y vuelve a abrir Lumora Sync.",
        "fr": "Python 3 est gratuit. Téléchargez-le sur python.org, installez-le, puis rouvrez Lumora Sync.",
        "ja": "Python 3は無料です。python.orgからダウンロードしてインストールし、もう一度Lumora Syncを開いてください。"],
    "download": ["de": "Python herunterladen", "en": "Download Python", "es": "Descargar Python",
                 "fr": "Télécharger Python", "ja": "Pythonをダウンロード"],
    "cancel": ["de": "Abbrechen", "en": "Cancel", "es": "Cancelar", "fr": "Annuler", "ja": "キャンセル"],
    "crashed": ["de": "Lumora Sync wurde unerwartet beendet", "en": "Lumora Sync quit unexpectedly",
                "es": "Lumora Sync se cerró inesperadamente", "fr": "Lumora Sync s’est arrêté de façon inattendue",
                "ja": "Lumora Syncが予期せず終了しました"],
    "crashedInfo": ["de": "Details stehen im Protokoll.", "en": "Details are in the log.",
                    "es": "Los detalles están en el registro.", "fr": "Les détails figurent dans le journal.",
                    "ja": "詳細はログに記録されています。"],
    "showLog": ["de": "Protokoll zeigen", "en": "Show Log", "es": "Mostrar registro",
                "fr": "Afficher le journal", "ja": "ログを表示"],
    "ok": ["de": "OK", "en": "OK", "es": "OK", "fr": "OK", "ja": "OK"],
    "busy": ["de": "Lumora Sync arbeitet noch", "en": "Lumora Sync is still working",
             "es": "Lumora Sync sigue trabajando", "fr": "Lumora Sync travaille encore",
             "ja": "Lumora Syncはまだ処理中です"],
    "busyInfo": [
        "de": "Gerade wird kopiert oder synchronisiert. Wenn du jetzt beendest, bricht der Vorgang ab.",
        "en": "Something is being copied or synced right now. Quitting now cancels it.",
        "es": "Ahora mismo se está copiando o sincronizando. Si sales ahora, se cancelará.",
        "fr": "Une copie ou une synchronisation est en cours. Quitter maintenant l’interrompt.",
        "ja": "コピーまたは同期の処理中です。いま終了すると中断されます。"],
    "quitAnyway": ["de": "Trotzdem beenden", "en": "Quit Anyway", "es": "Salir de todos modos",
                   "fr": "Quitter quand même", "ja": "終了する"],
]

func tr(_ key: String) -> String { texts[key]?[lang] ?? texts[key]?["en"] ?? key }

// ---------------------------------------------------------------- Hilfen

/// Läuft schon etwas auf dem Port (z. B. ein zweites Lumora Sync)?
func portInUse() -> Bool {
    let fd = socket(AF_INET, SOCK_STREAM, 0)
    guard fd >= 0 else { return false }
    defer { close(fd) }
    var addr = sockaddr_in()
    addr.sin_family = sa_family_t(AF_INET)
    addr.sin_port = in_port_t(UInt16(port).bigEndian)
    addr.sin_addr.s_addr = inet_addr("127.0.0.1")
    let r = withUnsafePointer(to: &addr) {
        $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { connect(fd, $0, socklen_t(MemoryLayout<sockaddr_in>.size)) }
    }
    return r == 0
}

/// Führt ein Programm aus und gibt Ausgabe und Exit-Code zurück (mit Zeitlimit).
func run(_ exe: String, _ args: [String], timeout: TimeInterval = 10) -> (String, Int32) {
    let p = Process()
    p.executableURL = URL(fileURLWithPath: exe)
    p.arguments = args
    let pipe = Pipe()
    p.standardOutput = pipe
    p.standardError = FileHandle.nullDevice
    do { try p.run() } catch { return ("", -1) }
    let deadline = Date().addingTimeInterval(timeout)
    while p.isRunning && Date() < deadline { usleep(20_000) }
    if p.isRunning { p.terminate(); return ("", -1) }
    let out = String(data: pipe.fileHandleForReading.readDataToEndOfFile(), encoding: .utf8) ?? ""
    return (out.trimmingCharacters(in: .whitespacesAndNewlines), p.terminationStatus)
}

/// Ein Python 3.8 oder neuer. Reihenfolge: python.org, Homebrew, der Pfad der Login-Shell (pyenv & Co.),
/// zuletzt Apples /usr/bin/python3 – das nur, wenn die Command Line Tools installiert sind, sonst
/// würde macOS mitten im Start deren Installation anbieten.
func findPython() -> String? {
    var candidates = [
        "/Library/Frameworks/Python.framework/Versions/Current/bin/python3",
        "/opt/homebrew/bin/python3",
        "/usr/local/bin/python3",
    ]
    let shell = ProcessInfo.processInfo.environment["SHELL"] ?? "/bin/zsh"
    let (fromShell, rc) = run(shell, ["-lc", "command -v python3"], timeout: 5)
    if rc == 0, fromShell.hasPrefix("/"), let line = fromShell.split(separator: "\n").last {
        candidates.append(String(line))
    }
    if run("/usr/bin/xcode-select", ["-p"], timeout: 5).1 == 0 {
        candidates.append("/usr/bin/python3")
    }
    var seen = Set<String>()
    for c in candidates where !seen.contains(c) {
        seen.insert(c)
        guard FileManager.default.isExecutableFile(atPath: c) else { continue }
        if run(c, ["-c", "import sys; sys.exit(0 if sys.version_info >= (3, 8) else 1)"]).1 == 0 {
            return c
        }
    }
    return nil
}

/// Wo die App wirklich liegt. Startet man sie direkt aus dem entpackten Download, führt macOS sie
/// von einem zufälligen Ort aus („App Translocation“); das Lumora-Paket daneben ist dann nur über
/// den Originalpfad zu finden.
func originalBundleURL() -> URL {
    let here = Bundle.main.bundleURL
    typealias IsTranslocated = @convention(c) (CFURL, UnsafeMutablePointer<DarwinBoolean>,
                                               UnsafeMutablePointer<Unmanaged<CFError>?>?) -> DarwinBoolean
    typealias OriginalPath = @convention(c) (CFURL, UnsafeMutablePointer<Unmanaged<CFError>?>?) -> Unmanaged<CFURL>?
    guard let h = dlopen("/System/Library/Frameworks/Security.framework/Security", RTLD_LAZY),
          let s1 = dlsym(h, "SecTranslocateIsTranslocatedURL"),
          let s2 = dlsym(h, "SecTranslocateCreateOriginalPathForURL") else { return here }
    var translocated = DarwinBoolean(false)
    guard unsafeBitCast(s1, to: IsTranslocated.self)(here as CFURL, &translocated, nil).boolValue,
          translocated.boolValue,
          let orig = unsafeBitCast(s2, to: OriginalPath.self)(here as CFURL, nil) else { return here }
    return orig.takeRetainedValue() as URL
}

/// Der PSP-Teil des Lumora-Pakets (für „Lumora installieren“), falls die App noch im Paket liegt.
func packageDist() -> String? {
    let app = originalBundleURL()
    for base in [app.deletingLastPathComponent().deletingLastPathComponent(), app.deletingLastPathComponent()] {
        let d = base.appendingPathComponent("PSP/GAME/LUMORA")
        if FileManager.default.fileExists(atPath: d.appendingPathComponent("EBOOT.PBP").path) { return d.path }
    }
    return nil
}

// ---------------------------------------------------------------- App

final class AppDelegate: NSObject, NSApplicationDelegate {
    var server: Process?
    var quitting = false
    let logURL = FileManager.default.homeDirectoryForCurrentUser
        .appendingPathComponent("Library/Logs/Lumora Sync.log")

    func applicationDidFinishLaunching(_ note: Notification) {
        buildMenu()
        if portInUse() {   // läuft schon: nur die Oberfläche zeigen
            NSWorkspace.shared.open(appURL)
            NSApp.terminate(nil)
            return
        }
        guard let python = findPython() else {
            NSApp.activate(ignoringOtherApps: true)
            let a = NSAlert()
            a.messageText = tr("noPython")
            a.informativeText = tr("noPythonInfo")
            a.addButton(withTitle: tr("download"))
            a.addButton(withTitle: tr("cancel"))
            if a.runModal() == .alertFirstButtonReturn {
                NSWorkspace.shared.open(URL(string: "https://www.python.org/downloads/macos/")!)
            }
            NSApp.terminate(nil)
            return
        }
        start(python)
    }

    func start(_ python: String) {
        guard let res = Bundle.main.resourceURL?.appendingPathComponent("Lumora Sync") else { return }
        try? FileManager.default.createDirectory(at: logURL.deletingLastPathComponent(), withIntermediateDirectories: true)
        FileManager.default.createFile(atPath: logURL.path, contents: nil)
        let log = try? FileHandle(forWritingTo: logURL)
        log?.write("Lumora Sync \(Bundle.main.infoDictionary?["CFBundleShortVersionString"] ?? "?") – Python: \(python)\n".data(using: .utf8)!)

        let p = Process()
        p.executableURL = URL(fileURLWithPath: python)
        // -I: nichts aus Umgebung/Arbeitsordner laden; -B: keine .pyc ins signierte App-Paket schreiben
        p.arguments = ["-I", "-B", res.appendingPathComponent("lumora_sync_gui.py").path, "--port", String(port)]
        p.currentDirectoryURL = res
        var env = ProcessInfo.processInfo.environment
        env["PYTHONIOENCODING"] = "utf-8"
        env["PYTHONDONTWRITEBYTECODE"] = "1"
        if let dist = packageDist() { env["LUMORA_DIST"] = dist }
        p.environment = env
        if let log = log { p.standardOutput = log; p.standardError = log }
        p.terminationHandler = { [weak self] proc in
            DispatchQueue.main.async { self?.serverEnded(proc.terminationStatus) }
        }
        do {
            try p.run()
            server = p
        } catch {
            log?.write("Start fehlgeschlagen: \(error)\n".data(using: .utf8)!)
            serverEnded(-1)
        }
    }

    func serverEnded(_ status: Int32) {
        if quitting { return }
        NSApp.activate(ignoringOtherApps: true)
        let a = NSAlert()
        a.alertStyle = .warning
        a.messageText = tr("crashed")
        a.informativeText = tr("crashedInfo")
        a.addButton(withTitle: tr("showLog"))
        a.addButton(withTitle: tr("ok"))
        if a.runModal() == .alertFirstButtonReturn {
            NSWorkspace.shared.activateFileViewerSelecting([logURL])
        }
        quitting = true
        NSApp.terminate(nil)
    }

    /// Läuft gerade ein Kopier- oder Sync-Vorgang?
    func jobRunning() -> Bool {
        guard server?.isRunning == true else { return false }
        var req = URLRequest(url: appURL.appendingPathComponent("api/job"))
        req.timeoutInterval = 2
        let sem = DispatchSemaphore(value: 0)
        var running = false
        URLSession.shared.dataTask(with: req) { data, _, _ in
            if let data = data, let obj = try? JSONSerialization.jsonObject(with: data) as? [String: Any] {
                running = (obj["running"] as? Bool) ?? false
            }
            sem.signal()
        }.resume()
        _ = sem.wait(timeout: .now() + 3)
        return running
    }

    func applicationShouldTerminate(_ sender: NSApplication) -> NSApplication.TerminateReply {
        if !quitting && jobRunning() {
            NSApp.activate(ignoringOtherApps: true)
            let a = NSAlert()
            a.messageText = tr("busy")
            a.informativeText = tr("busyInfo")
            a.addButton(withTitle: tr("cancel"))
            a.addButton(withTitle: tr("quitAnyway"))
            if a.runModal() == .alertFirstButtonReturn { return .terminateCancel }
        }
        return .terminateNow
    }

    func applicationWillTerminate(_ note: Notification) {
        quitting = true
        if let p = server, p.isRunning {
            p.terminate()
            let deadline = Date().addingTimeInterval(3)
            while p.isRunning && Date() < deadline { usleep(20_000) }
            if p.isRunning { kill(p.processIdentifier, SIGKILL) }
        }
    }

    // Klick aufs Dock-Symbol: Oberfläche wieder öffnen
    func applicationShouldHandleReopen(_ sender: NSApplication, hasVisibleWindows flag: Bool) -> Bool {
        NSWorkspace.shared.open(appURL)
        return false
    }

    func applicationDockMenu(_ sender: NSApplication) -> NSMenu? {
        let m = NSMenu()
        m.addItem(withTitle: tr("open"), action: #selector(openUI), keyEquivalent: "")
        return m
    }

    @objc func openUI() { NSWorkspace.shared.open(appURL) }

    func buildMenu() {
        let main = NSMenu()
        let appItem = NSMenuItem()
        main.addItem(appItem)
        let m = NSMenu()
        m.addItem(withTitle: tr("about"), action: #selector(NSApplication.orderFrontStandardAboutPanel(_:)), keyEquivalent: "")
        m.addItem(.separator())
        m.addItem(withTitle: tr("open"), action: #selector(openUI), keyEquivalent: "o")
        m.addItem(.separator())
        m.addItem(withTitle: tr("quit"), action: #selector(NSApplication.terminate(_:)), keyEquivalent: "q")
        appItem.submenu = m
        NSApp.mainMenu = main
    }
}

let app = NSApplication.shared
let delegate = AppDelegate()
app.delegate = delegate
app.setActivationPolicy(.regular)
app.run()
