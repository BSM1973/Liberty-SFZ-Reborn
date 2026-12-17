import AppKit
import CoreGraphics
import Foundation

private struct CheckFailure: LocalizedError {
    let message: String
    var errorDescription: String? { message }
}

private func check(_ condition: Bool, _ message: String) throws {
    if !condition { throw CheckFailure(message: message) }
}

@main
struct StudioIntegration {
    @MainActor private static func waitUntilIdle(_ model: PublisherModel) async throws {
        let deadline = Date().addingTimeInterval(60)
        while model.busy {
            try check(Date() < deadline, "La création n’a pas rendu la main.")
            try await Task.sleep(nanoseconds: 50_000_000)
        }
    }

    // Open the delivered bundle through the same Launch Services used by Finder.
    // On a headless runner CoreGraphics may not publish other processes' windows.
    @MainActor private static func checkLaunch(_ bundle: URL) async throws {
        let options = NSWorkspace.OpenConfiguration()
        options.activates = true
        options.createsNewApplicationInstance = true
        let launched = try await NSWorkspace.shared.openApplication(at: bundle, configuration: options)
        defer { _ = launched.terminate() }
        let deadline = Date().addingTimeInterval(12)
        while !launched.isFinishedLaunching && !launched.isTerminated && Date() < deadline {
            try await Task.sleep(nanoseconds: 100_000_000)
        }
        try check(launched.isFinishedLaunching && !launched.isTerminated && launched.activationPolicy == .regular,
                  "Le bundle n’a pas démarré comme application graphique.")
        try check(launched.bundleURL?.resolvingSymlinksInPath().standardizedFileURL.path ==
                  bundle.resolvingSymlinksInPath().standardizedFileURL.path,
                  "Launch Services a ouvert une autre copie de l’application.")
        for _ in 0..<20 {
            try await Task.sleep(nanoseconds: 100_000_000)
            let windows = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements], kCGNullWindowID) as? [[String: Any]]
            if let windows, windows.contains(where: {
                ($0[kCGWindowOwnerPID as String] as? NSNumber)?.int32Value == launched.processIdentifier
                    && ($0[kCGWindowLayer as String] as? NSNumber)?.intValue == 0
            }) {
                print("Launch Services opened the packaged application and displayed its window.")
                return
            }
        }
        try check(!launched.isTerminated, "L’application s’est refermée pendant son ouverture.")
        try check(!CGPreflightScreenCaptureAccess(), "La session autorise la lecture des fenêtres, mais celle de l’éditeur ne s’est pas affichée.")
        print("Launch Services opened the native application. This session did not report a visible window.")
    }

    @MainActor private static func checkNewIdentity(in folder: URL) async throws {
        let directory = folder.appendingPathComponent("Nouvelle identité")
        let model = PublisherModel(keys: PublisherKeys(directory: directory))
        try check(model.keyStatus == .missing, "Une première ouverture doit proposer la création d’une identité.")
        model.createKeys(password: "autre essai")
        try await waitUntilIdle(model)
        try check(model.keyStatus == .ready && model.errorMessage == nil,
                  model.errorMessage ?? "La première création d’identité a échoué.")
        let privateFile = directory.appendingPathComponent("PublisherPrivateKey.pem")
        let original = try Data(contentsOf: privateFile)
        try check(String(decoding: original, as: UTF8.self).contains("ENCRYPTED"), "La clé créée doit être chiffrée.")
        let access = try FileManager.default.attributesOfItem(atPath: privateFile.path)[.posixPermissions] as? NSNumber
        try check(access?.intValue == 0o600, "La clé privée doit être lisible uniquement par son propriétaire.")
        // Simulate restoration of an incomplete backup in this disposable folder.
        try FileManager.default.removeItem(at: directory.appendingPathComponent("PublisherPublicKey.pem"))
        model.refreshKeys()
        try check(model.keyStatus == .incomplete, "Une identité partielle doit être signalée.")
        model.createKeys(password: "autre essai")
        try await waitUntilIdle(model)
        try check(model.errorMessage != nil && model.keyStatus == .incomplete, "Le bouton ne doit pas remplacer l’identité partielle.")
        try check(try Data(contentsOf: privateFile) == original, "La clé privée restaurée doit rester intacte.")
    }

    @MainActor private static func run(app: URL, folder: URL) async throws {
        try await checkLaunch(app)
        try await checkNewIdentity(in: folder)
        let manager = FileManager.default
        let keyDir = folder.appendingPathComponent("Keys")
        let privateFile = keyDir.appendingPathComponent("PublisherPrivateKey.pem")
        let publicFile = keyDir.appendingPathComponent("PublisherPublicKey.pem")
        let originalPrivate = try Data(contentsOf: privateFile)
        let originalPublic = try Data(contentsOf: publicFile)
        let keys = PublisherKeys(directory: keyDir)
        let inspector = app.appendingPathComponent("Contents/Helpers/RebornInspectFactory")
        try check(manager.isExecutableFile(atPath: inspector.path), "Analyseur SFZ absent de l’application livrée.")
        let model = PublisherModel(keys: keys, inspector: inspector)
        try check(model.keyStatus == .ready, "La paire de clés de l’ancien kit n’a pas été reconnue.")
        let exported = folder.appendingPathComponent("Clé à transmettre.pem")
        model.exportPublicKey(to: exported)
        try await waitUntilIdle(model)
        try check(model.errorMessage == nil, model.errorMessage ?? "Impossible d’exporter la clé publique.")
        try check(try Data(contentsOf: exported) == originalPublic, "La clé exportée a changé.")
        try check(String(data: originalPublic, encoding: .utf8)?.contains("BEGIN PUBLIC KEY") == true,
                  "Le fichier destiné au transfert doit être la clé publique.")

        let source = folder.appendingPathComponent("Sources privées")
        let destination = folder.appendingPathComponent("Livraisons")
        let entry = "Pianos/Étude.sfz"
        model.chooseSource(source)
        try await waitUntilIdle(model)
        try check(Set(model.instruments) == Set([entry, "Essai.sfz"]) && model.selected == Set(model.instruments),
                  "Sélection initiale : \(model.instruments), cochés : \(model.selected), état : \(model.errorMessage ?? model.status)")
        model.title = "Piano feutré"
        try check(model.identifier == "piano-feutre", "Le nom commercial doit donner un identifiant utilisable.")
        model.toggle("Essai.sfz")
        try check(model.selected == [entry] && model.canBuild, "La sélection affichée doit permettre de créer uniquement la banque choisie.")
        model.build(to: destination, password: "essai éditeur", mode: .commercial)
        try await waitUntilIdle(model)
        try check(model.errorMessage != nil && model.commercialZipURL == nil,
                  "La livraison commerciale ne doit pas démarrer sans configuration Apple et Windows.")
        try check(try manager.contentsOfDirectory(atPath: destination.path).isEmpty,
                  "Une livraison non configurée ne doit rien créer.")
        let payloadOutput = folder.appendingPathComponent("Payload seul")
        try manager.createDirectory(at: payloadOutput, withIntermediateDirectories: false)
        let payload = try PublisherEngine.build(source: source, entries: [entry], name: model.title,
            id: model.identifier, version: model.version, destination: payloadOutput, password: "essai éditeur",
            keys: keys, inspector: inspector, makeMacPackage: false, progress: { _ in })
        try check(payload.installer == nil && manager.fileExists(atPath: payload.pack.appendingPathComponent("manifest.sig").path),
                  "La génération Windows doit signer les données sans créer de PKG inutile.")
        try check(manager.fileExists(atPath: app.appendingPathComponent("Contents/Resources/library-windows.iss").path)
                    && manager.fileExists(atPath: app.appendingPathComponent("Contents/Resources/notarize-library-local.sh").path),
                  "Le bundle doit contenir les deux modules de livraison.")
        model.build(to: destination, password: "mot de passe incorrect")
        try await waitUntilIdle(model)
        try check(model.errorMessage?.localizedCaseInsensitiveContains("mot de passe") == true && model.installerURL == nil,
                  "Un mot de passe erroné doit produire une erreur visible.")
        try check(try manager.contentsOfDirectory(atPath: destination.path).isEmpty,
                  "Une livraison incomplète est restée après une erreur.")

        model.build(to: destination, password: "essai éditeur")
        try await waitUntilIdle(model)
        try check(model.errorMessage == nil, model.errorMessage ?? "La génération a échoué.")
        guard let installer = model.installerURL, let pack = model.windowsFolderURL else {
            throw CheckFailure(message: "Les commandes pour retrouver les livraisons sont indisponibles.")
        }
        try check(manager.fileExists(atPath: installer.path) && manager.fileExists(atPath: pack.path),
                  "Livraison absente des emplacements annoncés dans la fenêtre.")
        try installer.path.write(to: folder.appendingPathComponent("installer-path"), atomically: true, encoding: .utf8)
        try pack.path.write(to: folder.appendingPathComponent("pack-path"), atomically: true, encoding: .utf8)
        try check(try Data(contentsOf: privateFile) == originalPrivate, "La clé privée existante a été modifiée.")
        try check(try Data(contentsOf: publicFile) == originalPublic, "La clé publique existante a été modifiée.")

        model.build(to: destination, password: "essai éditeur")
        try await waitUntilIdle(model)
        try check(model.errorMessage != nil && model.installerURL == nil && manager.fileExists(atPath: installer.path),
                  "Une livraison existante doit être conservée si son identifiant et sa version sont réutilisés.")
    }

    @MainActor static func main() async {
        do {
            try check(CommandLine.arguments.count == 3, "Usage: StudioIntegration <app> <fixture>")
            try await run(app: URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true),
                          folder: URL(fileURLWithPath: CommandLine.arguments[2], isDirectory: true))
        } catch {
            FileHandle.standardError.write(Data(("StudioIntegration: " + error.localizedDescription + "\n").utf8))
            exit(1)
        }
    }
}
