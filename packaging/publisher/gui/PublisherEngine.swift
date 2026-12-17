import Foundation
import CryptoKit
import Darwin

enum PublisherEngine {
    struct Failure: LocalizedError {
        let message: String
        var errorDescription: String? { message }
        init(_ text: String) { message = text }
    }

    private static let fm = FileManager.default
    private static let audioExtensions: Set<String> = ["wav", "wave", "aif", "aiff", "aifc", "flac", "ogg", "mp3"]

    static func slug(for title: String) -> String {
        let latin = title.applyingTransform(.toLatin, reverse: false) ?? title
        let folded = latin.folding(options: [.diacriticInsensitive, .widthInsensitive],
                                   locale: Locale(identifier: "en_US_POSIX")).lowercased()
        let slug = folded.replacingOccurrences(of: "[^a-z0-9]+", with: "-", options: .regularExpression)
        let short = String(slug.trimmingCharacters(in: CharacterSet(charactersIn: "-")).prefix(64))
            .trimmingCharacters(in: CharacterSet(charactersIn: "-"))
        return reserved(short) ? "lib-" + short : short
    }

    static func validate(name: String, id: String, version: String) throws {
        guard !name.isEmpty, name.unicodeScalars.count <= 128,
              name == name.trimmingCharacters(in: .whitespacesAndNewlines),
              name.rangeOfCharacter(from: CharacterSet.controlCharacters.union(.newlines)) == nil else {
            throw Failure("Choisis un nom de librairie sur une ligne, de 1 à 128 caractères.")
        }
        guard !id.isEmpty, id.utf8.count <= 64,
              id.range(of: #"\A[a-z0-9]+(?:-[a-z0-9]+)*\z"#, options: .regularExpression) != nil,
              !reserved(id) else {
            throw Failure("L’identifiant utilise des lettres minuscules, des chiffres et des tirets, sur 64 caractères au maximum.")
        }
        guard version.range(of: #"\A(?:0|[1-9][0-9]{0,4})(?:\.(?:0|[1-9][0-9]{0,4})){2}\z"#,
                            options: .regularExpression) != nil,
              version.split(separator: ".").allSatisfy({ (Int($0) ?? Int.max) <= 65535 }) else {
            throw Failure("Indique une version comme 1.0.0, avec trois nombres compris entre 0 et 65535.")
        }
    }

    static func build(source: URL, entries: [String], name: String, id: String, version: String,
                      destination: URL, password: String, keys: PublisherKeys, inspector: URL? = nil,
                      makeMacPackage: Bool = true, progress: (String) -> Void) throws -> (installer: URL?, pack: URL) {
        try validate(name: name, id: id, version: version)
        guard !entries.isEmpty, Set(entries).count == entries.count else {
            throw Failure("Sélectionne au moins un instrument SFZ et vérifie que chaque entrée est unique.")
        }
        guard try source.resourceValues(forKeys: [.isSymbolicLinkKey]).isSymbolicLink != true else {
            throw Failure("Choisis le dossier source d’origine.")
        }
        let root = source.resolvingSymlinksInPath().standardizedFileURL
        let output = destination.resolvingSymlinksInPath().standardizedFileURL
        guard try root.resourceValues(forKeys: [.isDirectoryKey]).isDirectory == true,
              try output.resourceValues(forKeys: [.isDirectoryKey]).isDirectory == true else {
            throw Failure("Choisis un dossier source et un dossier de livraison existants.")
        }
        var relationship: FileManager.URLRelationship = .other
        try fm.getRelationship(&relationship, ofDirectoryAt: root, toItemAt: output)
        guard relationship == .other else {
            throw Failure("Choisis un dossier de livraison en dehors du dossier des SFZ.")
        }
        let inspectorURL = inspector ?? Bundle.main.bundleURL.appendingPathComponent("Contents/Helpers/RebornInspectFactory")
        guard fm.isExecutableFile(atPath: inspectorURL.path) else {
            throw Failure("Le module de lecture SFZ est indisponible. Rouvre une copie complète de Liberty Library Studio.")
        }
        let release = output.appendingPathComponent("\(id)-\(version)", isDirectory: true)
        guard !fm.fileExists(atPath: release.path) else { throw existingRelease(release) }
        let work = output.appendingPathComponent(".liberty-\(UUID().uuidString)", isDirectory: true)
        try fm.createDirectory(at: work, withIntermediateDirectories: false, attributes: [.posixPermissions: 0o700])
        defer { try? fm.removeItem(at: work) }
        let staging = work.appendingPathComponent("livraison", isDirectory: true)
        let pack = staging.appendingPathComponent(id, isDirectory: true)
        let content = pack.appendingPathComponent("Content", isDirectory: true)
        try fm.createDirectory(at: content, withIntermediateDirectories: true)
        let assets = try collect(entries: entries, root: root, work: work, inspector: inspectorURL,
                                 keys: keys, progress: progress)
        var hashes = [String: String]()
        for (index, asset) in assets.sorted(by: { $0.key < $1.key }).enumerated() {
            guard !keys.containsPrivateMaterial(at: asset.value) else {
                throw Failure("Une clé privée ne peut pas faire partie de la librairie.")
            }
            progress("Copie des fichiers · \(index + 1) sur \(assets.count)")
            let target = content.appendingPathComponent(asset.key)
            try fm.createDirectory(at: target.deletingLastPathComponent(), withIntermediateDirectories: true)
            hashes[asset.key] = try copyAndHash(input: asset.value, target: target)
        }

        progress("Signature de la librairie…")
        let manifest: [String: Any] = ["format": 1, "id": id, "name": name, "version": version,
                                       "instruments": entries, "files": hashes]
        let bytes = try JSONSerialization.data(withJSONObject: manifest, options: [.sortedKeys, .withoutEscapingSlashes])
        guard bytes.count <= 8 * 1024 * 1024 else { throw Failure("Le catalogue dépasse la taille maximale de 8 Mio.") }
        let manifestURL = pack.appendingPathComponent("manifest.json")
        try bytes.write(to: manifestURL, options: .withoutOverwriting)
        try keys.sign(manifest: manifestURL, signature: pack.appendingPathComponent("manifest.sig"), password: password)
        // The installer runs as root. Its payload must remain readable by the musician.
        try normalisePayloadPermissions(pack)

        let pkgName = "Liberty-SFZ-Reborn-\(id)-\(version)-macOS.pkg"
        let stagedPkg = staging.appendingPathComponent(pkgName)
        if makeMacPackage {
            let scripts = inspectorURL.deletingLastPathComponent().deletingLastPathComponent()
                .appendingPathComponent("Resources/LibraryAccessScripts", isDirectory: true)
            guard fm.isExecutableFile(atPath: scripts.appendingPathComponent("postinstall").path) else {
                throw Failure("Le module de permissions des librairies est absent. Rouvre une copie complète de Liberty Library Studio.")
            }
            progress("Création de l’installateur Mac…")
            let pkg = try PublisherProcess.run(URL(fileURLWithPath: "/usr/bin/pkgbuild"), [
            "--root", pack.path, "--install-location", "/Library/Application Support/Liberty Music Software/Liberty SFZ Reborn/Libraries/" + id,
            "--identifier", "com.libertymusicsoftware.sfzreborn.library." + id, "--version", version,
            "--ownership", "recommended", "--scripts", scripts.path, stagedPkg.path
        ])
        guard pkg.status == 0, fm.isReadableFile(atPath: stagedPkg.path) else {
            throw Failure("macOS n’a pas pu créer l’installateur.\n" + pkg.output.trimmingCharacters(in: .whitespacesAndNewlines))
        }
        }
        // Both paths share the chosen volume. Refuse concurrent releases with the same ID/version.
        if renamex_np(staging.path, release.path, UInt32(RENAME_EXCL)) != 0 {
            let code = errno
            if code == EEXIST || code == ENOTEMPTY { throw existingRelease(release) }
            if code == ENOTSUP {
                try fm.moveItem(at: staging, to: release)
            } else {
                throw NSError(domain: NSPOSIXErrorDomain, code: Int(code))
            }
        }
        return (makeMacPackage ? release.appendingPathComponent(pkgName) : nil, release.appendingPathComponent(id, isDirectory: true))
    }

    private static func existingRelease(_ url: URL) -> Failure {
        Failure("Une livraison « \(url.lastPathComponent) » existe déjà. Augmente la version ou choisis un autre dossier.")
    }

    private static func reserved(_ component: String) -> Bool {
        let base = String(component.prefix { $0 != "." }).trimmingCharacters(in: .whitespaces).uppercased()
        return ["NUL","AUX","PRN","CON","CONIN$","CONOUT$"].contains(base)
            || base.range(of: #"\A(?:COM|LPT)[1-9¹²³]\z"#, options: .regularExpression) != nil
    }

    private static func validComponent(_ part: String) -> Bool {
        !part.isEmpty && !part.hasSuffix(".") && !part.hasSuffix(" ") && !reserved(part)
            && part.rangeOfCharacter(from: CharacterSet(charactersIn: "<>:\"|?*\\").union(.controlCharacters)) == nil
    }

    private static func locate(_ reference: String, parent: [String], root: URL) throws -> (path: String, url: URL) {
        let value = reference.replacingOccurrences(of: "\\", with: "/")
        guard !value.isEmpty, !value.hasPrefix("/") else { throw Failure("Référence de fichier non relative : " + reference) }
        var parts = parent
        var url = parent.reduce(root) { $0.appendingPathComponent($1) }
        for piece in value.split(separator: "/", omittingEmptySubsequences: true) {
            let part = String(piece)
            if part == "." { continue }
            if part == ".." {
                guard !parts.isEmpty else { throw Failure("Un fichier demandé se trouve hors du dossier source : " + reference) }
                parts.removeLast()
                url.deleteLastPathComponent()
            } else {
                guard validComponent(part) else { throw Failure("Nom de fichier incompatible avec le catalogue : " + part) }
                let next = url.appendingPathComponent(part)
                guard (try? next.resourceValues(forKeys: [.isSymbolicLinkKey]).isSymbolicLink) != true else {
                    throw Failure("Un lien symbolique est utilisé dans la banque : " + reference)
                }
                parts.append(part)
                url = next
            }
        }
        let relative = parts.joined(separator: "/")
        guard !relative.isEmpty, relative.utf8.count <= 16384,
              (try? url.resourceValues(forKeys: [.isRegularFileKey]).isRegularFile) == true else {
            throw Failure("Fichier introuvable dans la librairie : " + reference)
        }
        return (relative, url)
    }

    private static func collect(entries: [String], root: URL, work: URL, inspector: URL,
                                keys: PublisherKeys, progress: (String) -> Void) throws -> [String: URL] {
        var assets = [String: URL]()
        var portablePaths = [String: String]()
        func register(_ relative: String, _ url: URL) throws {
            var name = ""
            for part in relative.split(separator: "/") {
                name += (name.isEmpty ? "" : "/") + String(part)
                let folded = name.precomposedStringWithCanonicalMapping.folding(options: .caseInsensitive,
                                                                               locale: Locale(identifier: "en_US_POSIX"))
                if let previous = portablePaths[folded], !previous.utf8.elementsEqual(name.utf8) {
                    throw Failure("Deux noms de fichiers se confondent sur Mac ou Windows : \(previous) et \(name).")
                }
                portablePaths[folded] = name
            }
            assets[relative] = url
        }
        for (index, entry) in entries.enumerated() {
            progress("Analyse des instruments · \(index + 1) sur \(entries.count)")
            let mapping = try locate(entry, parent: [], root: root)
            guard mapping.path.utf8.elementsEqual(entry.utf8), mapping.url.pathExtension.lowercased() == "sfz" else {
                throw Failure("Entrée SFZ invalide : " + entry)
            }
            let flattened = work.appendingPathComponent("mapping-\(index).sfz")
            let inventory = work.appendingPathComponent("assets-\(index).txt")
            let scan = try PublisherProcess.run(inspector, [root.path, entry, flattened.path, inventory.path])
            guard scan.status == 0 else {
                throw Failure("Lecture impossible de « \(entry) ».\n" + scan.output.trimmingCharacters(in: .whitespacesAndNewlines))
            }
            try register(entry, flattened)
            let folder = entry.split(separator: "/").dropLast().map(String.init)
            let records = try String(contentsOf: inventory, encoding: .utf8)
            for record in records.split(separator: "\n") {
                if record.hasPrefix("mapping ") {
                    let original = URL(fileURLWithPath: String(record.dropFirst(8)))
                    guard !keys.containsPrivateMaterial(at: original) else {
                        throw Failure("Une clé privée a été référencée dans le SFZ.")
                    }
                    continue
                }
                guard record.hasPrefix("sample ") else { throw Failure("Inventaire SFZ incomplet pour " + entry) }
                let sample = try locate(String(record.dropFirst(7)), parent: folder, root: root)
                guard audioExtensions.contains(sample.url.pathExtension.lowercased()) else {
                    throw Failure("Format audio non pris en charge : " + sample.path)
                }
                try register(sample.path, sample.url)
            }
        }
        return assets
    }

    private static func copyAndHash(input: URL, target: URL) throws -> String {
        let reader = try FileHandle(forReadingFrom: input)
        defer { try? reader.close() }
        guard fm.createFile(atPath: target.path, contents: nil, attributes: [.posixPermissions: 0o644]) else {
            throw Failure("Impossible d’écrire le fichier « \(target.lastPathComponent) ».")
        }
        let writer = try FileHandle(forWritingTo: target)
        defer { try? writer.close() }
        var hash = SHA256()
        while true {
            let atEnd = try autoreleasepool { () throws -> Bool in
                guard let chunk = try reader.read(upToCount: 1024 * 1024), !chunk.isEmpty else { return true }
                try writer.write(contentsOf: chunk)
                hash.update(data: chunk)
                return false
            }
            if atEnd { break }
        }
        try writer.close()
        return hash.finalize().map { String(format: "%02x", $0) }.joined()
    }

    private static func normalisePayloadPermissions(_ root: URL) throws {
        let contents = try fm.subpathsOfDirectory(atPath: root.path)
        for relative in [""] + contents {
            let url = relative.isEmpty ? root : root.appendingPathComponent(relative)
            let info = try url.resourceValues(forKeys: [.isDirectoryKey])
            try fm.setAttributes([.posixPermissions: info.isDirectory == true ? 0o755 : 0o644], ofItemAtPath: url.path)
        }
    }
}
