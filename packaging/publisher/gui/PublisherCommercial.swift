import Foundation
import Darwin

enum PublisherDeliveryMode: String, CaseIterable {
    case mac, windows, commercial, test
    var title: String {
        switch self {
        case .mac: return "Créer l’installateur macOS"
        case .windows: return "Créer l’installateur Windows"
        case .commercial: return "Créer le pack commercial complet"
        case .test: return "Créer un PKG de test (non notarisé)"
        }
    }
    var needsMac: Bool { self == .mac || self == .commercial }
    var needsWindows: Bool { self == .windows || self == .commercial }
}

struct PublisherDeliveryConfiguration {
    var installerIdentity = ""
    var notaryProfile = ""
    var wine = ""
    var iscc = ""
    var winePrefix = ""

    func validate(_ mode: PublisherDeliveryMode) throws {
        if mode.needsMac {
            guard installerIdentity.hasPrefix("Developer ID Installer:"), !notaryProfile.isEmpty else {
                throw PublisherEngine.Failure("Dans Réglages de livraison, indique ton certificat Developer ID Installer et le profil Apple du Trousseau.")
            }
        }
        if mode.needsWindows {
            guard !wine.isEmpty, wine.hasPrefix("/"), FileManager.default.isExecutableFile(atPath: wine),
                  !iscc.isEmpty, iscc.hasPrefix("/"), FileManager.default.isReadableFile(atPath: iscc),
                  URL(fileURLWithPath: iscc).lastPathComponent.lowercased() == "iscc.exe" else {
                throw PublisherEngine.Failure("Dans Réglages de livraison, sélectionne Wine pour macOS et ISCC.exe (Inno Setup 6.3 ou ultérieur dans Wine).")
            }
            guard winePrefix.isEmpty || (winePrefix.hasPrefix("/") && FileManager.default.fileExists(atPath: winePrefix)) else {
                throw PublisherEngine.Failure("Le préfixe Wine sélectionné est introuvable.")
            }
        }
    }
}

struct PublisherDeliveryOutput {
    var installer: URL?
    var pack: URL?
    var windowsInstaller: URL?
    var commercialZip: URL?
    var folder: URL
    var notarized = false
}

enum PublisherCommercial {
    private static let fm = FileManager.default

    static func build(source: URL, entries: [String], name: String, id: String, version: String,
                      destination: URL, password: String, keys: PublisherKeys, inspector: URL?,
                      mode: PublisherDeliveryMode, configuration: PublisherDeliveryConfiguration,
                      progress: (String) -> Void) throws -> PublisherDeliveryOutput {
        try configuration.validate(mode)
        if mode == .test {
            let result = try PublisherEngine.build(source: source, entries: entries, name: name, id: id,
                version: version, destination: destination, password: password, keys: keys, inspector: inspector, progress: progress)
            return PublisherDeliveryOutput(installer: result.installer, pack: result.pack, folder: result.pack.deletingLastPathComponent())
        }
        // Verify the output is distinct before creating even a temporary directory.
        let root = source.resolvingSymlinksInPath().standardizedFileURL
        let output = destination.resolvingSymlinksInPath().standardizedFileURL
        var relationship: FileManager.URLRelationship = .other
        try fm.getRelationship(&relationship, ofDirectoryAt: root, toItemAt: output)
        guard relationship == .other else { throw PublisherEngine.Failure("Choisis un dossier de livraison en dehors des sources SFZ.") }
        let releaseName = "\(id)-\(version)-\(mode.rawValue)"
        let final = output.appendingPathComponent(releaseName, isDirectory: true)
        guard !fm.fileExists(atPath: final.path) else {
            throw PublisherEngine.Failure("Cette livraison existe déjà. Choisis un autre dossier ou augmente la version.")
        }
        let temp = output.appendingPathComponent(".liberty-commercial-\(UUID().uuidString)", isDirectory: true)
        try fm.createDirectory(at: temp, withIntermediateDirectories: false, attributes: [.posixPermissions: 0o700])
        defer { try? fm.removeItem(at: temp) }
        let signed = try PublisherEngine.build(source: source, entries: entries, name: name, id: id,
            version: version, destination: temp, password: password, keys: keys, inspector: inspector,
            makeMacPackage: mode.needsMac, progress: progress)
        let staging = temp.appendingPathComponent("Delivery", isDirectory: true)
        let client = staging.appendingPathComponent("Client", isDirectory: true)
        try fm.createDirectory(at: client, withIntermediateDirectories: true)
        let base = "Liberty-SFZ-Reborn-\(id)-\(version)"
        var macRelative: String?
        var winRelative: String?
        var zipRelative: String?
        if mode.needsWindows {
            progress("Création de l’installateur Windows x64…")
            let directory = client.appendingPathComponent("Windows", isDirectory: true)
            try fm.createDirectory(at: directory, withIntermediateDirectories: false)
            let executable = try buildWindows(pack: signed.pack, directory: directory, name: name, id: id,
                                               version: version, configuration: configuration)
            winRelative = "Client/Windows/" + executable.lastPathComponent
        }
        if mode.needsMac {
            progress("Liberty Release Center : signature et notarisation Apple…")
            guard let unsigned = signed.installer else { throw PublisherEngine.Failure("Le PKG source est absent.") }
            let directory = client.appendingPathComponent("macOS", isDirectory: true)
            try fm.createDirectory(at: directory, withIntermediateDirectories: false)
            let filename = base + "-macOS-SIGNED-NOTARIZED.pkg"
            let pkg = directory.appendingPathComponent(filename)
            let receipt = staging.appendingPathComponent("Apple-notarization.json")
            let helper = try resource("notarize-library-local.sh")
            _ = try run(URL(fileURLWithPath: "/bin/bash"), [helper.path, unsigned.path, pkg.path, receipt.path,
                configuration.installerIdentity, configuration.notaryProfile], failure: "Liberty Release Center : notarisation non validée.")
            guard fm.isReadableFile(atPath: pkg.path), fm.isReadableFile(atPath: receipt.path) else {
                throw PublisherEngine.Failure("Le PKG notarisé ou le reçu Apple est absent.")
            }
            macRelative = "Client/macOS/" + filename
        }
        let guide = """
        LIBERTY MUSIC SOFTWARE
        \(name) — version \(version)
        
        1. Installe Liberty SFZ Reborn (version 0.9.3 ou ultérieure) si nécessaire.
        2. Quitte ton logiciel de MAO et Liberty SFZ Reborn.
        3. Sur Mac, ouvre le PKG du dossier macOS. Sur Windows x64, extrais le ZIP complet,
           conserve les éventuels fichiers .bin à côté de l’EXE et lance l’installateur.
        4. Rouvre Liberty SFZ Reborn. Dans Bibliothèque, clique sur Actualiser les librairies,
           puis sélectionne \(name) dans Toutes les catégories.
        Les sons sont disponibles hors ligne. Ne déplace pas les échantillons installés.
        """
        try guide.write(to: client.appendingPathComponent("INSTALLATION.txt"), atomically: true, encoding: .utf8)
        if mode == .commercial {
            progress("Création du ZIP commercial…")
            let filename = base + "-Pack-commercial.zip"
            let archive = staging.appendingPathComponent(filename)
            _ = try run(URL(fileURLWithPath: "/usr/bin/ditto"), ["-c", "-k", "--norsrc", client.path, archive.path],
                        failure: "Impossible de créer le ZIP commercial.")
            _ = try run(URL(fileURLWithPath: "/usr/bin/unzip"), ["-tq", archive.path], failure: "Le ZIP commercial est incomplet.")
            zipRelative = filename
        }
        // Never publish an incomplete or unvalidated commercial directory.
        guard renamex_np(staging.path, final.path, UInt32(RENAME_EXCL)) == 0 else {
            throw NSError(domain: NSPOSIXErrorDomain, code: Int(errno))
        }
        return PublisherDeliveryOutput(installer: macRelative.map { final.appendingPathComponent($0) },
            windowsInstaller: winRelative.map { final.appendingPathComponent($0) },
            commercialZip: zipRelative.map { final.appendingPathComponent($0) }, folder: final, notarized: mode.needsMac)
    }

    private static func resource(_ name: String) throws -> URL {
        guard let url = Bundle.main.url(forResource: name, withExtension: nil), fm.isReadableFile(atPath: url.path) else {
            throw PublisherEngine.Failure("Le module \(name) est absent. Réinstalle Liberty Library Studio.")
        }
        return url
    }

    @discardableResult private static func run(_ tool: URL, _ args: [String], environment: [String: String]? = nil,
                                                failure: String) throws -> String {
        let result = try PublisherProcess.run(tool, args, environment: environment)
        guard result.status == 0 else {
            throw PublisherEngine.Failure(failure + "\n" + result.output.trimmingCharacters(in: .whitespacesAndNewlines))
        }
        return result.output
    }

    private static func buildWindows(pack: URL, directory: URL, name: String, id: String, version: String,
                                     configuration: PublisherDeliveryConfiguration) throws -> URL {
        let wine = URL(fileURLWithPath: configuration.wine)
        var env = ProcessInfo.processInfo.environment
        if !configuration.winePrefix.isEmpty { env["WINEPREFIX"] = configuration.winePrefix }
        env["WINEDEBUG"] = "-all"
        func windowsPath(_ url: URL) throws -> String {
            let result = try run(wine, ["winepath.exe", "-w", url.path], environment: env,
                                 failure: "Wine ne peut pas convertir le chemin : " + url.lastPathComponent)
            guard let value = result.split(whereSeparator: { $0.isNewline }).last(where: {
                $0.range(of: #"^[A-Za-z]:\\.*"#, options: .regularExpression) != nil
            }) else { throw PublisherEngine.Failure("Wine n’a pas donné de chemin Windows valide.") }
            return String(value)
        }
        let script = try resource("library-windows.iss")
        let compiler = try windowsPath(URL(fileURLWithPath: configuration.iscc))
        let source = try windowsPath(pack), output = try windowsPath(directory), iss = try windowsPath(script)
        var total: Int64 = 0
        guard let enumerator = fm.enumerator(at: pack, includingPropertiesForKeys: [.isRegularFileKey, .fileSizeKey]) else {
            throw PublisherEngine.Failure("Le dossier signé est inaccessible.")
        }
        for case let file as URL in enumerator {
            let info = try file.resourceValues(forKeys: [.isRegularFileKey, .fileSizeKey])
            if info.isRegularFile == true { total += Int64(info.fileSize ?? 0) }
        }
        var arguments = [compiler, "/DPackSource=" + source, "/DPackId=" + id, "/DPackVersion=" + version,
                         "/DPackName=" + name.replacingOccurrences(of: "{", with: "{{"), "/O" + output]
        if total > 1_500_000_000 { arguments.append("/DSplitPayload") }
        arguments.append(iss)
        _ = try run(wine, arguments, environment: env,
                    failure: "Inno Setup n’a pas créé l’installateur Windows. Vérifie Wine et ISCC.exe (6.3 ou ultérieur).")
        let executable = directory.appendingPathComponent("Liberty-SFZ-Reborn-\(id)-\(version)-Windows-Setup.exe")
        guard fm.isReadableFile(atPath: executable.path) else { throw PublisherEngine.Failure("L’EXE Windows attendu est absent.") }
        let file = try FileHandle(forReadingFrom: executable)
        defer { try? file.close() }
        guard try file.read(upToCount: 2) == Data([77, 90]) else { throw PublisherEngine.Failure("Le fichier Windows n’est pas un EXE valide.") }
        return executable
    }
}
