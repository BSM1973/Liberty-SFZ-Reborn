import Combine
import Foundation

typealias PublisherKeyStatus = PublisherKeys.State

@MainActor
final class PublisherModel: ObservableObject {
    @Published private(set) var sourceFolder: URL?
    @Published private(set) var instruments: [String] = []
    @Published var selected: Set<String> = []
    @Published var title = "" {
        didSet {
            if !usesCustomIdentifier { identifier = Self.makeIdentifier(title) }
        }
    }
    @Published var version = "1.0.0"
    @Published private(set) var identifier = ""
    @Published private(set) var keyStatus: PublisherKeyStatus
    @Published private(set) var busy = false
    @Published private(set) var status = ""
    @Published var errorMessage: String?
    @Published private(set) var installerURL: URL?
    @Published private(set) var windowsFolderURL: URL?

    private let keys: PublisherKeys
    private let inspector: URL?
    private var usesCustomIdentifier = false
    private var activeID: UUID?
    private var scan: Task<[String], Error>?

    init(keys: PublisherKeys = PublisherKeys(), inspector: URL? = nil) {
        self.keys = keys
        self.inspector = inspector
        keyStatus = keys.state
    }

    var validationMessage: String? {
        do {
            try PublisherEngine.validate(name: title, id: identifier, version: version)
            return nil
        } catch { return error.localizedDescription }
    }

    var canBuild: Bool {
        !busy && sourceFolder != nil && !selected.isEmpty && keyStatus == .ready && validationMessage == nil
    }

    var canExport: Bool { !busy && keyStatus == .ready }

    nonisolated static func makeIdentifier(_ title: String) -> String {
        PublisherEngine.slug(for: title)
    }

    func setCustomIdentifier(_ value: String) {
        usesCustomIdentifier = !value.isEmpty
        identifier = usesCustomIdentifier ? value : Self.makeIdentifier(title)
    }

    func refreshKeys() { keyStatus = keys.state }

    func toggle(_ path: String) {
        guard !busy, instruments.contains(path) else { return }
        if selected.contains(path) { selected.remove(path) } else { selected.insert(path) }
    }

    func selectAll(_ enabled: Bool) {
        guard !busy else { return }
        selected = enabled ? Set(instruments) : []
    }

    nonisolated static func findInstruments(in folder: URL) throws -> [String] {
        let properties: Set<URLResourceKey> = [.isDirectoryKey, .isRegularFileKey, .isSymbolicLinkKey]
        let folderInfo = try folder.resourceValues(forKeys: properties)
        guard folder.isFileURL, folderInfo.isDirectory == true, folderInfo.isSymbolicLink != true else {
            throw PublisherInputError("Choisis un dossier qui contient tes fichiers SFZ.")
        }
        let root = folder.resolvingSymlinksInPath().standardizedFileURL
        let prefix = root.pathComponents
        var issue: Error?
        guard let walker = FileManager.default.enumerator(at: root,
                includingPropertiesForKeys: Array(properties),
                options: [.skipsHiddenFiles, .skipsPackageDescendants], errorHandler: { url, _ in
                    issue = PublisherInputError("Impossible de lire « \(url.lastPathComponent) ». Vérifie les autorisations du dossier.")
                    return false
                }) else {
            throw PublisherInputError("Impossible de parcourir ce dossier.")
        }
        var found: [String] = []
        for case let file as URL in walker {
            try Task.checkCancellation()
            let info = try file.resourceValues(forKeys: properties)
            if info.isSymbolicLink == true { walker.skipDescendants(); continue }
            guard info.isRegularFile == true, file.pathExtension.lowercased() == "sfz" else { continue }
            let parts = file.pathComponents
            guard parts.starts(with: prefix), parts.count > prefix.count else {
                throw PublisherInputError("Le fichier « \(file.lastPathComponent) » est en dehors du dossier choisi.")
            }
            found.append(parts.dropFirst(prefix.count).joined(separator: "/"))
        }
        if let issue = issue { throw issue }
        return found.sorted { $0.localizedStandardCompare($1) == .orderedAscending }
    }

    func chooseSource(_ folder: URL) {
        guard !busy || scan != nil else { return }
        scan?.cancel()
        let id = begin("Recherche des instruments…")
        let oldDefaultName = sourceFolder?.lastPathComponent
        sourceFolder = folder
        if title.isEmpty || title == oldDefaultName { title = folder.lastPathComponent }
        instruments = []
        selected = []
        installerURL = nil
        windowsFolderURL = nil
        let task = Task.detached(priority: .userInitiated) { try Self.findInstruments(in: folder) }
        scan = task
        Task {
            let result = await task.result
            guard activeID == id else { return }
            scan = nil
            switch result {
            case .success(let files):
                instruments = files
                selected = Set(files)
                if files.isEmpty {
                    finish(id, message: "Aucun SFZ trouvé. Choisis le dossier contenant tes instruments.")
                } else {
                    finish(id, message: files.count == 1 ? "1 instrument trouvé." : "\(files.count) instruments trouvés.")
                }
            case .failure(let error):
                finish(id, error: error)
            }
        }
    }

    func createKeys(password: String) {
        guard !busy else { return }
        refreshKeys()
        guard keyStatus != .ready else { return }
        guard keyStatus == .missing else {
            errorMessage = "L’identité éditeur est incomplète. Restaure les fichiers de ta sauvegarde."
            return
        }
        guard !password.isEmpty else { errorMessage = "Saisis un mot de passe."; return }
        let id = begin("Création de l’identité éditeur…")
        let keys = self.keys
        Task {
            let result = await Task.detached(priority: .userInitiated) { try keys.create(password: password) }.result
            guard activeID == id else { return }
            refreshKeys()
            switch result {
            case .success: finish(id, message: "Ton identité éditeur est prête.")
            case .failure(let error): finish(id, error: error)
            }
        }
    }

    func exportPublicKey(to url: URL) {
        guard !busy else { return }
        refreshKeys()
        guard canExport else { errorMessage = "La clé publique de l’éditeur est indisponible."; return }
        let id = begin("Export de la clé publique…")
        let keys = self.keys
        Task {
            let result = await Task.detached(priority: .userInitiated) { try keys.exportPublicKey(to: url) }.result
            switch result {
            case .success: finish(id, message: "Clé publique exportée dans « \(url.lastPathComponent) ».")
            case .failure(let error): finish(id, error: error)
            }
        }
    }

    func build(to destination: URL, password: String) {
        guard !busy else { return }
        refreshKeys()
        guard keyStatus == .ready else { errorMessage = "Vérifie ton identité éditeur avant de créer l’installateur."; return }
        guard let source = sourceFolder else { errorMessage = "Choisis le dossier de ta librairie."; return }
        let entries = instruments.filter { selected.contains($0) }
        guard !entries.isEmpty else { errorMessage = "Sélectionne au moins un instrument SFZ."; return }
        if let problem = validationMessage { errorMessage = problem; return }
        guard !password.isEmpty else { errorMessage = "Saisis le mot de passe de ta clé éditeur."; return }
        let id = begin("Préparation de la librairie…")
        installerURL = nil
        windowsFolderURL = nil
        let name = title, slug = identifier, releaseVersion = version, keys = self.keys, inspector = self.inspector
        Task {
            let result = await Task.detached(priority: .userInitiated) {
                try PublisherEngine.build(source: source, entries: entries, name: name, id: slug,
                    version: releaseVersion, destination: destination, password: password,
                    keys: keys, inspector: inspector) { progress in
                        Task { @MainActor in
                            if self.activeID == id { self.status = progress }
                        }
                    }
            }.result
            guard activeID == id else { return }
            switch result {
            case .success(let output):
                installerURL = output.installer
                windowsFolderURL = output.pack
                finish(id, message: "L’installateur de « \(name) » est prêt.")
            case .failure(let error):
                finish(id, error: error)
            }
        }
    }

    private func begin(_ message: String) -> UUID {
        let id = UUID()
        activeID = id
        errorMessage = nil
        status = message
        busy = true
        return id
    }

    private func finish(_ id: UUID, message: String = "", error: Error? = nil) {
        guard activeID == id else { return }
        activeID = nil
        busy = false
        status = message
        errorMessage = error?.localizedDescription
    }
}

private struct PublisherInputError: LocalizedError {
    let errorDescription: String?
    init(_ message: String) { errorDescription = message }
}
