import AppKit
import Foundation

/// The only plaintext source stays on the Mac and on the disposable trusted Release Center runner.
/// All GitHub assets carrying bank data or installers are age-authenticated ciphertext.
final class PublisherRemote {
    private static let repository = "BSM1973/Liberty-ECHO-86"
    private static let workflow = "sfz-bank-commercial.yml"
    private static let partSize = 512 * 1024 * 1024
    private static let maxParts = 256
    private let fm = FileManager.default
    private let gh: URL
    private let age: URL
    private let keygen: URL
    private let env: [String: String]
    private let progress: (String) -> Void

    private struct Asset: Decodable {
        let name: String
        let size: Int
        let state: String
        let uploader: Uploader?
        struct Uploader: Decodable { let login: String }
    }
    private struct Draft: Decodable {
        let id: Int64
        let draft: Bool
        let tag_name: String
    }
    private struct Part: Codable {
        let name: String
        let size: Int
    }
    private struct Inventory: Codable { let parts: [Part] }
    private struct Run: Decodable {
        let databaseId: Int64
        let status: String
        let conclusion: String?
        let displayTitle: String
    }

    init(progress: @escaping (String) -> Void) throws {
        self.progress = progress
        let helpers = Bundle.main.bundleURL.appendingPathComponent("Contents/Helpers")
        gh = helpers.appendingPathComponent("gh")
        age = helpers.appendingPathComponent("age")
        keygen = helpers.appendingPathComponent("age-keygen")
        let config = FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent(
            "Library/Application Support/Liberty Music Software/SFZ Reborn Publisher/GitHub", isDirectory: true)
        try FileManager.default.createDirectory(at: config, withIntermediateDirectories: true, attributes: [.posixPermissions: 0o700])
        var environment = ProcessInfo.processInfo.environment
        for key in ["GH_TOKEN", "GITHUB_TOKEN", "GH_ENTERPRISE_TOKEN", "GITHUB_ENTERPRISE_TOKEN", "GH_HOST", "GH_REPO", "GH_DEBUG"] {
            environment.removeValue(forKey: key)
        }
        environment["GH_CONFIG_DIR"] = config.path
        environment["GH_NO_UPDATE_NOTIFIER"] = "1"
        environment["GH_NO_EXTENSION_UPDATE_NOTIFIER"] = "1"
        environment["NO_COLOR"] = "1"
        env = environment
        guard [gh, age, keygen].allSatisfy({ FileManager.default.isExecutableFile(atPath: $0.path) }) else {
            throw PublisherEngine.Failure("Les outils intégrés du Release Center sont absents. Réinstalle Liberty Library Studio.")
        }
    }

    private func invoke(_ executable: URL, _ args: [String], failure: String,
                        outputLimit: Int = 16_384, onOutput: ((String) -> Void)? = nil) throws -> String {
        let result = try PublisherProcess.run(executable, args, environment: env, outputLimit: outputLimit, onOutput: onOutput)
        guard result.status == 0 else { throw PublisherEngine.Failure(failure) }
        return result.output
    }

    private func git(_ args: [String], failure: String = "Connexion au Liberty Release Center impossible.") throws -> String {
        try invoke(gh, args, failure: failure, outputLimit: 4 * 1024 * 1024)
    }

    private func json<T: Decodable>(_ type: T.Type, _ content: String) throws -> T {
        try JSONDecoder().decode(type, from: Data(content.utf8))
    }

    func authenticate() throws {
        func login() -> String? {
            try? git(["api", "user", "--jq", ".login"]).trimmingCharacters(in: .whitespacesAndNewlines)
        }
        if login()?.lowercased() == "bsm1973" { return }
        progress("Première connexion GitHub : autorise Liberty Library Studio dans ton navigateur.")
        var accumulated = ""
        var displayedCode = false
        var opened = false
        _ = try invoke(gh, ["auth", "login", "--hostname", "github.com", "--git-protocol", "https",
                          "--web", "--clipboard", "--skip-ssh-key"], failure: "Connexion GitHub non terminée. Relance la création.", onOutput: { chunk in
            accumulated += chunk
            if !displayedCode, let range = accumulated.range(of: #"\b[A-Z0-9]{4}-[A-Z0-9]{4}\b"#, options: .regularExpression) {
                let code = String(accumulated[range])
                displayedCode = true
                self.progress("GitHub : code \(code) — autorise la connexion dans ton navigateur.")
            }
            if !opened, let range = accumulated.range(of: #"https://github\.com/login/(device|oauth/authorize)[^\s]*"#, options: .regularExpression),
               let url = URL(string: String(accumulated[range])), url.host == "github.com" {
                opened = true
                Task { @MainActor in NSWorkspace.shared.open(url) }
            }
        })
        guard login()?.lowercased() == "bsm1973" else {
            throw PublisherEngine.Failure("Connecte-toi au compte GitHub BSM1973, puis relance la création.")
        }
    }

    private func checkDraft(_ tag: String, _ id: Int64) throws {
        let draft = try json(Draft.self, git(["api", "repos/\(Self.repository)/releases/\(id)"]))
        guard draft.draft, draft.tag_name == tag, draft.id == id else {
            throw PublisherEngine.Failure("Le brouillon privé temporaire n’est plus disponible. Aucun fichier ne sera publié.")
        }
    }

    private func assets(_ tag: String, _ id: Int64) throws -> [String: Asset] {
        try checkDraft(tag, id)
        let pages = try json([[Asset]].self, git(["api", "--paginate", "--slurp",
            "repos/\(Self.repository)/releases/\(id)/assets?per_page=100"]))
        return Dictionary(pages.flatMap { $0 }.filter { $0.state == "uploaded" }.map { ($0.name, $0) },
                          uniquingKeysWith: { first, _ in first })
    }

    private func upload(_ file: URL, _ tag: String, _ id: Int64) throws {
        try checkDraft(tag, id)
        _ = try git(["release", "upload", tag, file.path, "--repo", Self.repository],
                    failure: "L’envoi chiffré a échoué. Vérifie ta connexion Internet.")
    }

    private func download(_ name: String, _ tag: String, _ id: Int64, _ destination: URL) throws -> URL {
        try checkDraft(tag, id)
        _ = try git(["release", "download", tag, "--repo", Self.repository, "--pattern", name, "--dir", destination.path],
                    failure: "Le téléchargement chiffré a échoué.")
        let url = destination.appendingPathComponent(name)
        guard fm.isReadableFile(atPath: url.path) else { throw PublisherEngine.Failure("Un fichier de livraison est manquant.") }
        return url
    }

    private func runStatus(_ tag: String) throws -> Run? {
        let runs = try json([Run].self, git(["run", "list", "--repo", Self.repository, "--workflow", Self.workflow,
            "--limit", "40", "--json", "databaseId,status,conclusion,displayTitle"]))
        return runs.first { $0.displayTitle == "Studio \(tag)" }
    }

    private func waitFor(_ names: [String], tag: String, id: Int64, seconds: TimeInterval) throws -> [String: Asset] {
        let deadline = Date().addingTimeInterval(seconds)
        while Date() < deadline {
            let current = try assets(tag, id)
            if let run = try runStatus(tag), run.status == "completed", run.conclusion != "success" {
                throw PublisherEngine.Failure("Le Release Center a arrêté la livraison (\(run.conclusion ?? "échec")). Aucun ZIP commercial n’a été créé.\nhttps://github.com/\(Self.repository)/actions/runs/\(run.databaseId)")
            }
            if names.allSatisfy({ current[$0]?.uploader?.login == "github-actions[bot]" }) { return current }
            Thread.sleep(forTimeInterval: 8)
        }
        throw PublisherEngine.Failure("Délai du Release Center dépassé. La livraison n’a pas été validée.")
    }

    private func splitAndUpload(_ encrypted: URL, tag: String, id: Int64, directory: URL) throws {
        let reader = try FileHandle(forReadingFrom: encrypted)
        defer { try? reader.close() }
        var entries = [Part]()
        while let first = try reader.read(upToCount: 1024 * 1024), !first.isEmpty {
            guard entries.count < Self.maxParts else { throw PublisherEngine.Failure("La banque est trop volumineuse pour une livraison unique.") }
            let name = String(format: "input-%04d.age", entries.count)
            let part = directory.appendingPathComponent(name)
            guard fm.createFile(atPath: part.path, contents: nil, attributes: [.posixPermissions: 0o600]) else {
                throw PublisherEngine.Failure("Impossible de préparer le transfert.")
            }
            let writer = try FileHandle(forWritingTo: part)
            var size = first.count
            do {
                try writer.write(contentsOf: first)
                while size < Self.partSize, let data = try reader.read(upToCount: min(1024 * 1024, Self.partSize - size)), !data.isEmpty {
                    try writer.write(contentsOf: data); size += data.count
                }
                try writer.close()
            } catch { try? writer.close(); throw error }
            progress("Envoi chiffré au Release Center · partie \(entries.count + 1)…")
            try upload(part, tag, id)
            try fm.removeItem(at: part)
            entries.append(Part(name: name, size: size))
        }
        guard !entries.isEmpty else { throw PublisherEngine.Failure("Le transfert est vide.") }
        let marker = directory.appendingPathComponent("input.ready.json")
        try JSONEncoder().encode(Inventory(parts: entries)).write(to: marker, options: .withoutOverwriting)
        try upload(marker, tag, id)
    }

    func deliver(pack: URL, mode: PublisherDeliveryMode, id bankID: String, version: String,
                 directory: URL, client: URL, receipt: URL) throws -> (mac: URL?, windows: URL?) {
        let tag = "studio-private-" + UUID().uuidString.replacingOccurrences(of: "-", with: "").lowercased()
        let created = try json(Draft.self, git(["api", "--method", "POST", "repos/\(Self.repository)/releases",
            "-f", "tag_name=\(tag)", "-f", "name=Studio — transfert chiffré temporaire", "-F", "draft=true",
            "-f", "body=Échange technique chiffré. Ne jamais publier ce brouillon."]))
        guard created.draft, created.tag_name == tag else { throw PublisherEngine.Failure("Impossible de créer un brouillon technique.") }
        let releaseID = created.id
        defer {
            if (try? checkDraft(tag, releaseID)) != nil {
                _ = try? git(["api", "--method", "DELETE", "repos/\(Self.repository)/releases/\(releaseID)"])
            }
        }

        let identity = directory.appendingPathComponent("client-identity.txt")
        _ = try invoke(keygen, ["-o", identity.path], failure: "Impossible de créer la clé temporaire.")
        let recipient = try invoke(keygen, ["-y", identity.path], failure: "Impossible de lire la clé temporaire.")
            .trimmingCharacters(in: .whitespacesAndNewlines)
        guard recipient.range(of: #"^age1[0-9a-z]{58}$"#, options: .regularExpression) != nil else {
            throw PublisherEngine.Failure("Clé de transfert invalide.")
        }
        _ = try git(["workflow", "run", Self.workflow, "--repo", Self.repository, "--ref", "main",
                    "-f", "tag=\(tag)", "-f", "release_id=\(releaseID)", "-f", "recipient=\(recipient)", "-f", "mode=\(mode.rawValue)"],
                    failure: "Impossible de lancer la livraison sur Liberty Release Center.")
        let platforms = (mode.needsMac ? ["mac"] : []) + (mode.needsWindows ? ["windows"] : [])
        progress("Liberty Release Center prépare les machines de livraison…")
        _ = try waitFor(platforms.map { "\($0).recipient" }, tag: tag, id: releaseID, seconds: 15 * 60)
        var recipients = [String]()
        for platform in platforms {
            let file = try download("\(platform).recipient", tag, releaseID, directory)
            let publicKey = try String(contentsOf: file, encoding: .utf8).trimmingCharacters(in: .whitespacesAndNewlines)
            guard publicKey.range(of: #"^age1[0-9a-z]{58}$"#, options: .regularExpression) != nil else {
                throw PublisherEngine.Failure("Le Release Center n’a pas fourni une clé de transfert valide.")
            }
            recipients += ["-r", publicKey]
        }
        progress("Préparation du transfert chiffré…")
        let archive = directory.appendingPathComponent("input.zip")
        _ = try invoke(URL(fileURLWithPath: "/usr/bin/ditto"), ["-c", "-k", "--norsrc", "--keepParent", pack.path, archive.path],
                       failure: "La banque n’a pas pu être archivée.")
        // The signed data package is temporary and can be removed after archiving.
        try fm.removeItem(at: pack)
        let encrypted = directory.appendingPathComponent("input.age")
        _ = try invoke(age, recipients + ["-o", encrypted.path, archive.path], failure: "Le chiffrement a échoué : aucun fichier n’a été envoyé.")
        try fm.removeItem(at: archive)
        try splitAndUpload(encrypted, tag: tag, id: releaseID, directory: directory)
        try fm.removeItem(at: encrypted)
        progress("Release Center : génération Windows et/ou notarisation Apple…")
        let ready = try waitFor(platforms.map { "\($0).ready.json" }, tag: tag, id: releaseID, seconds: 140 * 60)
        // Do not accept final files if the workflow later fails.
        let completionDeadline = Date().addingTimeInterval(180)
        var succeeded = false
        while Date() < completionDeadline {
            if let run = try runStatus(tag), run.status == "completed" {
                guard run.conclusion == "success" else {
                    throw PublisherEngine.Failure("La validation Release Center a échoué : \(run.conclusion ?? "échec").")
                }
                succeeded = true; break
            }
            Thread.sleep(forTimeInterval: 4)
        }
        guard succeeded else { throw PublisherEngine.Failure("La validation finale du Release Center n’a pas été confirmée.") }

        var mac: URL?
        var windows: URL?
        let base = "Liberty-SFZ-Reborn-\(bankID)-\(version)"
        for platform in platforms {
            let marker = try download("\(platform).ready.json", tag, releaseID, directory)
            guard (try marker.resourceValues(forKeys: [.fileSizeKey]).fileSize ?? 0) <= 65_536 else {
                throw PublisherEngine.Failure("Inventaire de livraison incorrect.")
            }
            let inventory = try JSONDecoder().decode(Inventory.self, from: Data(contentsOf: marker))
            guard !inventory.parts.isEmpty, inventory.parts.count <= Self.maxParts else { throw PublisherEngine.Failure("Livraison incomplète.") }
            let encryptedResult = directory.appendingPathComponent("\(platform).age")
            guard fm.createFile(atPath: encryptedResult.path, contents: nil) else { throw PublisherEngine.Failure("Écriture impossible.") }
            let writer = try FileHandle(forWritingTo: encryptedResult)
            do {
                for (index, part) in inventory.parts.enumerated() {
                    let expected = "\(platform)-" + String(format: "%04d.age", index)
                    guard part.name == expected, part.size > 0, part.size <= Self.partSize,
                          ready[part.name]?.size == part.size, ready[part.name]?.uploader?.login == "github-actions[bot]" else {
                        throw PublisherEngine.Failure("Une partie de l’installateur est manquante ou non authentifiée.")
                    }
                    progress("Téléchargement de l’installateur \(platform == "mac" ? "macOS" : "Windows") · \(index + 1)/\(inventory.parts.count)…")
                    let data = try download(part.name, tag, releaseID, directory)
                    guard try data.resourceValues(forKeys: [.fileSizeKey]).fileSize == part.size else {
                        throw PublisherEngine.Failure("Téléchargement incomplet.")
                    }
                    let reader = try FileHandle(forReadingFrom: data)
                    defer { try? reader.close() }
                    while let chunk = try reader.read(upToCount: 1024 * 1024), !chunk.isEmpty { try writer.write(contentsOf: chunk) }
                    try fm.removeItem(at: data)
                }
                try writer.close()
            } catch { try? writer.close(); throw error }
            let zip = directory.appendingPathComponent("\(platform)-result.zip")
            _ = try invoke(age, ["-d", "-i", identity.path, "-o", zip.path, encryptedResult.path],
                           failure: "Le résultat chiffré n’a pas été authentifié.")
            try fm.removeItem(at: encryptedResult)
            let listed = try invoke(URL(fileURLWithPath: "/usr/bin/unzip"), ["-Z", "-1", zip.path],
                                    failure: "La livraison ZIP est invalide.", outputLimit: 1024 * 1024)
            let files = listed.split(whereSeparator: { $0.isNewline }).map(String.init)
            let macName = base + "-macOS-SIGNED-NOTARIZED.pkg"
            let winName = base + "-Windows-Setup.exe"
            let winPrefix = base + "-Windows-Setup"
            if platform == "mac" {
                guard Set(files) == Set([macName, "Apple-notarization.json"]), files.count == 2 else {
                    throw PublisherEngine.Failure("Contenu de la livraison Mac inattendu.")
                }
            } else {
                guard files.contains(winName), Set(files).count == files.count,
                      files.allSatisfy({ $0 == winName || ($0.hasPrefix(winPrefix + "-") && $0.hasSuffix(".bin") &&
                          $0.range(of: #"[/\\]"#, options: .regularExpression) == nil) }) else {
                    throw PublisherEngine.Failure("Contenu de la livraison Windows inattendu.")
                }
            }
            let result = client.appendingPathComponent(platform == "mac" ? "macOS" : "Windows", isDirectory: true)
            try fm.createDirectory(at: result, withIntermediateDirectories: false)
            _ = try invoke(URL(fileURLWithPath: "/usr/bin/unzip"), ["-q", zip.path, "-d", result.path],
                           failure: "Impossible d’extraire l’installateur.")
            try fm.removeItem(at: zip)
            if platform == "mac" {
                let pkg = result.appendingPathComponent(macName)
                let apple = result.appendingPathComponent("Apple-notarization.json")
                let response = try JSONSerialization.jsonObject(with: Data(contentsOf: apple)) as? [String: Any]
                guard response?["status"] as? String == "Accepted" else {
                    throw PublisherEngine.Failure("La notarisation Apple n’est pas confirmée.")
                }
                _ = try invoke(URL(fileURLWithPath: "/usr/sbin/pkgutil"), ["--check-signature", pkg.path],
                               failure: "La signature du PKG n’a pas été validée.")
                _ = try invoke(URL(fileURLWithPath: "/usr/sbin/spctl"), ["--assess", "--type", "install", pkg.path],
                               failure: "Gatekeeper n’a pas validé le PKG.")
                try fm.moveItem(at: apple, to: receipt)
                mac = pkg
            } else {
                let executable = result.appendingPathComponent(winName)
                let handle = try FileHandle(forReadingFrom: executable)
                defer { try? handle.close() }
                guard try handle.read(upToCount: 2) == Data([77, 90]) else {
                    throw PublisherEngine.Failure("Le résultat Windows n’est pas un EXE.")
                }
                windows = executable
            }
        }
        try fm.removeItem(at: identity)
        return (mac, windows)
    }
}
