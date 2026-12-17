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
                      mode: PublisherDeliveryMode,
                      progress: @escaping (String) -> Void) throws -> PublisherDeliveryOutput {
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
        let remote = try PublisherRemote(progress: progress)
        try remote.authenticate()
        let signed = try PublisherEngine.build(source: source, entries: entries, name: name, id: id,
            version: version, destination: temp, password: password, keys: keys, inspector: inspector,
            makeMacPackage: false, progress: progress)
        let staging = temp.appendingPathComponent("Delivery", isDirectory: true)
        let client = staging.appendingPathComponent("Client", isDirectory: true)
        try fm.createDirectory(at: client, withIntermediateDirectories: true)
        let base = "Liberty-SFZ-Reborn-\(id)-\(version)"
        let result = try remote.deliver(pack: signed.pack, mode: mode, id: id, version: version,
            directory: temp, client: client, receipt: staging.appendingPathComponent("Apple-notarization.json"))
        let macRelative = result.mac.map { "Client/macOS/" + $0.lastPathComponent }
        let winRelative = result.windows.map { "Client/Windows/" + $0.lastPathComponent }
        var zipRelative: String?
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

    @discardableResult private static func run(_ tool: URL, _ args: [String], failure: String) throws -> String {
        let result = try PublisherProcess.run(tool, args)
        guard result.status == 0 else { throw PublisherEngine.Failure(failure) }
        return result.output
    }
}
