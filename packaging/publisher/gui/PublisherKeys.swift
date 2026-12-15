import Foundation
import Darwin

struct PublisherKeys {
    enum State: Equatable { case missing, ready, incomplete }

    struct Failure: LocalizedError {
        let message: String
        var errorDescription: String? { message }
        init(_ text: String) { message = text }
    }

    private let directory: URL
    private let files = FileManager.default
    private let openssl = URL(fileURLWithPath: "/usr/bin/openssl")
    private var privateFile: URL { directory.appendingPathComponent("PublisherPrivateKey.pem") }

    func containsPrivateMaterial(at url: URL) -> Bool {
        sameFile(url, privateFile)
    }
    private var publicFile: URL { directory.appendingPathComponent("PublisherPublicKey.pem") }

    init(directory: URL = FileManager.default.homeDirectoryForCurrentUser
        .appendingPathComponent("Library/Application Support/Liberty Music Software/SFZ Reborn Publisher/Keys", isDirectory: true)) {
        self.directory = directory
    }

    var state: State {
        let secret = try? files.attributesOfItem(atPath: privateFile.path)
        let shared = try? files.attributesOfItem(atPath: publicFile.path)
        if secret == nil && shared == nil { return .missing }
        guard secret?[.type] as? FileAttributeType == .typeRegular,
              ((secret?[.size] as? NSNumber)?.intValue ?? 0) > 0,
              files.isReadableFile(atPath: privateFile.path),
              shared?[.type] as? FileAttributeType == .typeRegular,
              (try? publicPEM(at: publicFile)) != nil else { return .incomplete }
        return .ready
    }

    func create(password: String) throws {
        let input = try passphrase(password)
        guard password.utf8.count >= 4 else {
            throw Failure("Choisis un mot de passe d’au moins quatre caractères.")
        }
        try files.createDirectory(at: directory, withIntermediateDirectories: true,
                                  attributes: [.posixPermissions: 0o700])
        let lockURL = directory.appendingPathComponent(".publisher-identity.lock")
        let fd = Darwin.open(lockURL.path, O_RDWR | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0o600)
        guard fd >= 0 else { throw Failure("Impossible d’accéder au dossier de ton identité éditeur.") }
        defer { Darwin.close(fd) }
        guard flock(fd, LOCK_EX) == 0 else { throw Failure("Ton identité éditeur est utilisée ailleurs.") }
        defer { _ = flock(fd, LOCK_UN) }
        guard state == .missing else {
            throw Failure("Des fichiers d’identité sont déjà présents. Conserve ta paire de clés existante.")
        }

        let temp = try temporaryFolder(in: directory)
        defer { try? files.removeItem(at: temp) }
        let secret = temp.appendingPathComponent("private.pem")
        let shared = temp.appendingPathComponent("public.pem")
        let created = try PublisherProcess.run(openssl,
            ["genrsa", "-aes256", "-passout", "stdin", "-out", secret.path, "3072"], input: input)
        guard created.status == 0 else { throw Failure("La création de la clé privée a échoué.") }
        let derived = try PublisherProcess.run(openssl,
            ["rsa", "-passin", "stdin", "-in", secret.path, "-pubout", "-out", shared.path], input: input)
        guard derived.status == 0 else { throw Failure("La création de la clé publique a échoué.") }
        let publicBytes = try publicPEM(at: shared)
        try validateRSA(publicBytes)
        for file in [secret, shared] {
            try files.setAttributes([.posixPermissions: 0o600], ofItemAtPath: file.path)
        }

        // link() is exclusive even if another publisher creates either key
        // during generation. The old command uses the same filenames.
        try files.linkItem(at: secret, to: privateFile)
        do {
            try files.linkItem(at: shared, to: publicFile)
        } catch {
            if sameFile(privateFile, secret) { try? files.removeItem(at: privateFile) }
            throw error
        }
    }

    func exportPublicKey(to destination: URL) throws {
        guard state == .ready else { throw Failure("L’identité éditeur est incomplète ou inaccessible.") }
        let data = try publicPEM(at: publicFile)
        try validateRSA(data)
        let target = destination.resolvingSymlinksInPath().standardizedFileURL
        guard target != privateFile.resolvingSymlinksInPath().standardizedFileURL,
              !sameFile(destination, privateFile) else {
            throw Failure("Choisis un autre emplacement pour la copie de ta clé publique.")
        }
        if sameFile(destination, publicFile) { return }
        try data.write(to: destination, options: .atomic)
    }

    func sign(manifest: URL, signature: URL, password: String) throws {
        guard state == .ready else { throw Failure("L’identité éditeur est incomplète ou inaccessible.") }
        let input = try passphrase(password)
        let temp = try temporaryFolder(in: signature.deletingLastPathComponent())
        defer { try? files.removeItem(at: temp) }
        let staged = temp.appendingPathComponent("signature")
        let result = try PublisherProcess.run(openssl,
            ["dgst", "-sha256", "-sign", privateFile.path, "-passin", "stdin",
             "-sigopt", "rsa_padding_mode:pkcs1", "-out", staged.path, manifest.path], input: input)
        guard result.status == 0 else {
            throw Failure("La signature a échoué. Vérifie le mot de passe de ta clé éditeur et réessaie.")
        }
        let checked = try PublisherProcess.run(openssl,
            ["dgst", "-sha256", "-verify", publicFile.path, "-signature", staged.path, manifest.path])
        guard checked.status == 0 else {
            throw Failure("La signature ne correspond pas à ta clé publique. Vérifie la paire de clés de ton éditeur.")
        }
        // A library may be built on an external volume that has no hard links.
        let signatureData = try Data(contentsOf: staged)
        guard (256...1024).contains(signatureData.count) else {
            throw Failure("Cette identité utilise une taille de clé incompatible avec le lecteur.")
        }
        try signatureData.write(to: signature, options: .withoutOverwriting)
    }

    private func passphrase(_ value: String) throws -> Data {
        guard !value.isEmpty, value.utf8.count <= 1023,
              !value.utf8.contains(0), !value.utf8.contains(10), !value.utf8.contains(13) else {
            throw Failure("Saisis ton mot de passe sur une seule ligne.")
        }
        var result = Data(value.utf8)
        result.append(10)
        return result
    }

    private func publicPEM(at url: URL) throws -> Data {
        let attrs = try files.attributesOfItem(atPath: url.path)
        let size = (attrs[.size] as? NSNumber)?.intValue ?? 0
        guard attrs[.type] as? FileAttributeType == .typeRegular, (1...4096).contains(size) else {
            throw Failure("Le fichier de clé publique est illisible.")
        }
        let file = try FileHandle(forReadingFrom: url)
        defer { try? file.close() }
        let data = try file.read(upToCount: 4097) ?? Data()
        let text = String(data: data, encoding: .ascii) ?? ""
        let lines = text.split(whereSeparator: { $0.isNewline })
        guard data.count <= 4096, lines.count >= 3, lines.first == "-----BEGIN PUBLIC KEY-----",
              lines.last == "-----END PUBLIC KEY-----",
              let der = Data(base64Encoded: lines.dropFirst().dropLast().joined()), !der.isEmpty else {
            throw Failure("Le fichier de clé publique ne contient pas une clé publique PEM valide.")
        }
        return data
    }

    private func validateRSA(_ pem: Data) throws {
        let result = try PublisherProcess.run(openssl, ["rsa", "-pubin", "-noout"], input: pem)
        guard result.status == 0 else { throw Failure("La clé publique RSA est illisible.") }
    }

    private func temporaryFolder(in parent: URL) throws -> URL {
        let folder = parent.appendingPathComponent(".publisher-" + UUID().uuidString, isDirectory: true)
        try files.createDirectory(at: folder, withIntermediateDirectories: false,
                                  attributes: [.posixPermissions: 0o700])
        return folder
    }

    private func sameFile(_ a: URL, _ b: URL) -> Bool {
        var first = stat(), second = stat()
        guard fstatat(AT_FDCWD, a.path, &first, 0) == 0,
              fstatat(AT_FDCWD, b.path, &second, 0) == 0 else { return false }
        return first.st_dev == second.st_dev && first.st_ino == second.st_ino
    }
}
