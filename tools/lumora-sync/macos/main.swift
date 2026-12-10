// Lumora Sync.app – kleiner Starter für macOS.
//
// Startet lumora_sync_gui.py (liegt in Contents/Resources/Lumora Sync) mit einem vorhandenen
// Python 3 – fehlt eines, lädt er einmalig ein eigenständiges Python nach (siehe PythonInstaller) –,
// öffnet die Oberfläche im Browser und hält ein Dock-Symbol, über das man Lumora Sync
// wieder öffnet oder beendet. Die App ist signiert und notarisiert – anders als ein .command-Skript,
// bei dem macOS nach dem Download warnt.
//
// Bauen: tools/lumora-sync/macos/build_app.sh

import AppKit
import CryptoKit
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
    "dlTitle": ["de": "Python wird geladen", "en": "Downloading Python", "es": "Descargando Python",
                "fr": "Téléchargement de Python", "ja": "Pythonをダウンロード中"],
    "dlInfo": [
        "de": "Lumora Sync braucht Python 3. Es wird jetzt einmalig geladen (ca. 22 MB) und nur für Lumora Sync gespeichert – ohne Installation.",
        "en": "Lumora Sync needs Python 3. It is now downloaded once (about 22 MB) and kept for Lumora Sync only – nothing is installed.",
        "es": "Lumora Sync necesita Python 3. Se descarga ahora una sola vez (unos 22 MB) y se guarda solo para Lumora Sync, sin instalar nada.",
        "fr": "Lumora Sync a besoin de Python 3. Il est téléchargé une seule fois (environ 22 Mo) et conservé uniquement pour Lumora Sync, sans installation.",
        "ja": "Lumora SyncにはPython 3が必要です。いまから一度だけダウンロードし（約22 MB）、Lumora Sync専用に保存します。インストールは不要です。"],
    "dlOf": ["de": "%@ von %@", "en": "%@ of %@", "es": "%@ de %@", "fr": "%@ sur %@", "ja": "%@ / %@"],
    "dlPrepare": ["de": "Wird geprüft und entpackt …", "en": "Checking and unpacking …", "es": "Comprobando y descomprimiendo…",
                  "fr": "Vérification et décompression…", "ja": "確認して展開しています…"],
    "dlFailed": ["de": "Python konnte nicht geladen werden", "en": "Python could not be downloaded",
                 "es": "No se pudo descargar Python", "fr": "Impossible de télécharger Python",
                 "ja": "Pythonをダウンロードできませんでした"],
    "dlFailedInfo": [
        "de": "Prüfe die Internetverbindung und versuche es erneut. Du kannst Python 3 auch selbst von python.org installieren.",
        "en": "Check your internet connection and try again. You can also install Python 3 yourself from python.org.",
        "es": "Comprueba la conexión a Internet y vuelve a intentarlo. También puedes instalar Python 3 desde python.org.",
        "fr": "Vérifiez la connexion Internet et réessayez. Vous pouvez aussi installer Python 3 vous-même depuis python.org.",
        "ja": "インターネット接続を確認して、もう一度お試しください。python.orgからPython 3を自分でインストールすることもできます。"],
    "retry": ["de": "Erneut versuchen", "en": "Try Again", "es": "Reintentar", "fr": "Réessayer", "ja": "再試行"],
    "download": ["de": "python.org öffnen", "en": "Open python.org", "es": "Abrir python.org",
                 "fr": "Ouvrir python.org", "ja": "python.orgを開く"],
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

// Python zum Nachladen, wenn auf dem Mac keines installiert ist: python-build-standalone
// (https://github.com/astral-sh/python-build-standalone), eigenständig, ohne Installation.
// Adresse und Prüfsumme sind fest – eine andere Datei wird abgewiesen.
let pyVersion = "3.13.18+20261208"
#if arch(arm64)
let pyArchive = "cpython-3.13.18%2B20261208-aarch64-apple-darwin-install_only_stripped.tar.gz"
let pySHA256 = "84822e190b61355cb221ae0f376a29e386f0017e908876914c6bc0a15886b45a"
#else
let pyArchive = "cpython-3.13.18%2B20261208-x86_64-apple-darwin-install_only_stripped.tar.gz"
let pySHA256 = "6680a3d717b40d522eb4b5bc3ee564b12d78e1b9dfb4a04630d8f158640aa1d0"
#endif
let pyURL = URL(string: "https://github.com/astral-sh/python-build-standalone/releases/download/20261208/\(pyArchive)")!
let supportDir = FileManager.default.homeDirectoryForCurrentUser
    .appendingPathComponent("Library/Application Support/Lumora Sync")
let managedPythonDir = supportDir.appendingPathComponent("python-\(pyVersion.replacingOccurrences(of: "+", with: "-"))")
let managedPython = managedPythonDir.appendingPathComponent("bin/python3").path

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
func runTool(_ exe: String, _ args: [String], timeout: TimeInterval = 10) -> (String, Int32) {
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
    // Zum Testen des Nachladens: LUMORA_SYNC_IGNORE_SYSTEM_PYTHON=1 übergeht vorhandenes Python
    if ProcessInfo.processInfo.environment["LUMORA_SYNC_IGNORE_SYSTEM_PYTHON"] == "1" {
        return FileManager.default.isExecutableFile(atPath: managedPython) ? managedPython : nil
    }
    var candidates = [
        "/Library/Frameworks/Python.framework/Versions/Current/bin/python3",
        "/opt/homebrew/bin/python3",
        "/usr/local/bin/python3",
    ]
    let shell = ProcessInfo.processInfo.environment["SHELL"] ?? "/bin/zsh"
    let (fromShell, rc) = runTool(shell, ["-lc", "command -v python3"], timeout: 5)
    if rc == 0, fromShell.hasPrefix("/"), let line = fromShell.split(separator: "\n").last {
        candidates.append(String(line))
    }
    if runTool("/usr/bin/xcode-select", ["-p"], timeout: 5).1 == 0 {
        candidates.append("/usr/bin/python3")
    }
    candidates.append(managedPython)   // früher nachgeladen
    var seen = Set<String>()
    for c in candidates where !seen.contains(c) {
        seen.insert(c)
        guard FileManager.default.isExecutableFile(atPath: c) else { continue }
        if runTool(c, ["-c", "import sys; sys.exit(0 if sys.version_info >= (3, 8) else 1)"]).1 == 0 {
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

// ---------------------------------------------------------------- Python nachladen

enum InstallResult { case success(String), cancelled, failed(String) }

/// Lädt das eigenständige Python, prüft die SHA-256-Summe, entpackt es nach
/// ~/Library/Application Support/Lumora Sync und zeigt dabei ein kleines Fenster mit Fortschritt.
final class PythonInstaller: NSObject, URLSessionDownloadDelegate, NSWindowDelegate {
    var window: NSWindow!
    let bar = NSProgressIndicator()
    let detail = NSTextField(labelWithString: "")
    var session: URLSession!
    var task: URLSessionDownloadTask?
    var done: ((InstallResult) -> Void)?
    var finished = false

    func run(_ completion: @escaping (InstallResult) -> Void) {
        done = completion
        buildWindow()
        session = URLSession(configuration: .ephemeral, delegate: self, delegateQueue: .main)
        task = session.downloadTask(with: pyURL)
        task?.resume()
    }

    func buildWindow() {
        window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 440, height: 170),
                          styleMask: [.titled, .closable], backing: .buffered, defer: false)
        window.title = "Lumora Sync"
        window.isReleasedWhenClosed = false
        window.delegate = self
        let v = window.contentView!
        let icon = NSImageView(image: NSApp.applicationIconImage)
        icon.frame = NSRect(x: 20, y: 96, width: 56, height: 56)
        let title = NSTextField(labelWithString: tr("dlTitle"))
        title.font = .boldSystemFont(ofSize: 13)
        title.frame = NSRect(x: 92, y: 132, width: 330, height: 18)
        let info = NSTextField(wrappingLabelWithString: tr("dlInfo"))
        info.font = .systemFont(ofSize: 11)
        info.frame = NSRect(x: 92, y: 74, width: 330, height: 56)
        bar.isIndeterminate = false
        bar.minValue = 0
        bar.maxValue = 1
        bar.frame = NSRect(x: 92, y: 50, width: 330, height: 20)
        detail.font = .systemFont(ofSize: 10)
        detail.textColor = .secondaryLabelColor
        detail.frame = NSRect(x: 92, y: 30, width: 230, height: 16)
        let cancel = NSButton(title: tr("cancel"), target: self, action: #selector(cancelPressed))
        cancel.frame = NSRect(x: 332, y: 12, width: 96, height: 30)
        cancel.keyEquivalent = "\u{1b}"
        [icon, title, info, bar, detail, cancel].forEach { v.addSubview($0) }
        window.center()
        window.makeKeyAndOrderFront(nil)
    }

    func finish(_ r: InstallResult) {
        guard !finished else { return }
        finished = true
        session.invalidateAndCancel()
        window.orderOut(nil)
        done?(r)
    }

    @objc func cancelPressed() {
        task?.cancel()
        finish(.cancelled)
    }

    func windowShouldClose(_ sender: NSWindow) -> Bool {
        cancelPressed()
        return false
    }

    func urlSession(_ s: URLSession, downloadTask: URLSessionDownloadTask, didWriteData _: Int64,
                    totalBytesWritten: Int64, totalBytesExpectedToWrite: Int64) {
        let f = ByteCountFormatter()
        f.countStyle = .file
        if totalBytesExpectedToWrite > 0 {
            bar.doubleValue = Double(totalBytesWritten) / Double(totalBytesExpectedToWrite)
            detail.stringValue = String(format: tr("dlOf"), f.string(fromByteCount: totalBytesWritten),
                                        f.string(fromByteCount: totalBytesExpectedToWrite))
        } else {
            detail.stringValue = f.string(fromByteCount: totalBytesWritten)
        }
    }

    func urlSession(_ s: URLSession, downloadTask: URLSessionDownloadTask, didFinishDownloadingTo location: URL) {
        // Die Datei verschwindet nach dieser Methode – deshalb sofort sichern
        let status = (downloadTask.response as? HTTPURLResponse)?.statusCode ?? 0
        guard status == 200 else { return finish(.failed("HTTP \(status)")) }
        let tmp = FileManager.default.temporaryDirectory.appendingPathComponent("lumora-python-\(UUID().uuidString).tar.gz")
        do { try FileManager.default.moveItem(at: location, to: tmp) } catch { return finish(.failed("\(error)")) }
        bar.isIndeterminate = true
        bar.startAnimation(nil)
        detail.stringValue = tr("dlPrepare")
        DispatchQueue.global(qos: .userInitiated).async {
            let r = PythonInstaller.unpack(tmp)
            try? FileManager.default.removeItem(at: tmp)
            DispatchQueue.main.async { self.finish(r) }
        }
    }

    func urlSession(_ s: URLSession, task: URLSessionTask, didCompleteWithError error: Error?) {
        if let e = error, !finished {
            if (e as NSError).code == NSURLErrorCancelled { return }
            finish(.failed(e.localizedDescription))
        }
    }

    /// Prüfsumme vergleichen, in einen Zwischenordner entpacken, testen und erst dann an den
    /// endgültigen Ort verschieben – ein abgebrochener Versuch hinterlässt kein halbes Python.
    static func unpack(_ archive: URL) -> InstallResult {
        guard let h = try? FileHandle(forReadingFrom: archive) else { return .failed("Datei nicht lesbar") }
        var hasher = SHA256()
        while let chunk = try? h.read(upToCount: 1 << 20), !chunk.isEmpty { hasher.update(data: chunk) }
        try? h.close()
        let digest = hasher.finalize().map { String(format: "%02x", $0) }.joined()
        guard digest == pySHA256 else { return .failed("Prüfsumme stimmt nicht: \(digest)") }

        let fm = FileManager.default
        let staging = supportDir.appendingPathComponent(".download-\(UUID().uuidString)")
        defer { try? fm.removeItem(at: staging) }
        do { try fm.createDirectory(at: staging, withIntermediateDirectories: true) } catch { return .failed("\(error)") }
        guard runTool("/usr/bin/tar", ["-xzf", archive.path, "-C", staging.path], timeout: 120).1 == 0 else {
            return .failed("Entpacken fehlgeschlagen")
        }
        let py = staging.appendingPathComponent("python/bin/python3").path
        guard runTool(py, ["-c", "import sys, ssl, zlib; sys.exit(0 if sys.version_info >= (3, 8) else 1)"], timeout: 30).1 == 0 else {
            return .failed("Python startet nicht")
        }
        try? fm.removeItem(at: managedPythonDir)
        do { try fm.moveItem(at: staging.appendingPathComponent("python"), to: managedPythonDir) } catch { return .failed("\(error)") }
        // ältere nachgeladene Versionen aufräumen
        for old in (try? fm.contentsOfDirectory(at: supportDir, includingPropertiesForKeys: nil)) ?? []
        where old.lastPathComponent.hasPrefix("python-") && old.lastPathComponent != managedPythonDir.lastPathComponent {
            try? fm.removeItem(at: old)
        }
        return .success(managedPython)
    }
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
        if let python = findPython() {
            start(python)
        } else {
            installPython()
        }
    }

    var installer: PythonInstaller?

    func installPython() {
        NSApp.activate(ignoringOtherApps: true)
        let inst = PythonInstaller()
        installer = inst
        inst.run { [weak self] result in
            guard let self = self else { return }
            self.installer = nil
            switch result {
            case .success(let python):
                self.start(python)
            case .cancelled:
                self.quitting = true
                NSApp.terminate(nil)
            case .failed(let why):
                self.writeLog("Python-Download fehlgeschlagen: \(why)\n")
                let a = NSAlert()
                a.alertStyle = .warning
                a.messageText = tr("dlFailed")
                a.informativeText = tr("dlFailedInfo")
                a.addButton(withTitle: tr("retry"))
                a.addButton(withTitle: tr("download"))
                a.addButton(withTitle: tr("cancel"))
                switch a.runModal() {
                case .alertFirstButtonReturn:
                    self.installPython()
                    return
                case .alertSecondButtonReturn:
                    NSWorkspace.shared.open(URL(string: "https://www.python.org/downloads/macos/")!)
                default:
                    break
                }
                self.quitting = true
                NSApp.terminate(nil)
            }
        }
    }

    func writeLog(_ text: String) {
        try? FileManager.default.createDirectory(at: logURL.deletingLastPathComponent(), withIntermediateDirectories: true)
        if !FileManager.default.fileExists(atPath: logURL.path) {
            FileManager.default.createFile(atPath: logURL.path, contents: nil)
        }
        if let h = try? FileHandle(forWritingTo: logURL) {
            h.seekToEndOfFile()
            h.write(text.data(using: .utf8)!)
            try? h.close()
        }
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
