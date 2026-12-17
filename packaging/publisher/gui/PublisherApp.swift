import AppKit
import SwiftUI
import UniformTypeIdentifiers

@main
struct LibertyLibraryStudio: App {
    var body: some Scene {
        Window("Liberty Library Studio", id: "publisher") {
            PublisherView()
        }
        .defaultSize(width: 930, height: 620)
        .windowResizability(.contentMinSize)
    }
}

private enum PasswordAction: Identifiable {
    case createIdentity
    case publish(URL, PublisherDeliveryMode)

    var id: String {
        switch self {
        case .createIdentity: return "create"
        case .publish(_, let mode): return "publish-" + mode.rawValue
        }
    }

    var creatingIdentity: Bool {
        if case .createIdentity = self { return true }
        return false
    }
}

@MainActor
private struct PublisherView: View {
    @StateObject private var model = PublisherModel()
    @State private var passwordAction: PasswordAction?
    @State private var advanced = false
    @State private var targeted = false
    @State private var showDeliverySettings = false
    @AppStorage("delivery.installerIdentity") private var installerIdentity = ""
    @AppStorage("delivery.notaryProfile") private var notaryProfile = ""
    @AppStorage("delivery.wine") private var wine = ""
    @AppStorage("delivery.iscc") private var iscc = ""
    @AppStorage("delivery.winePrefix") private var winePrefix = ""

    private var configuration: PublisherDeliveryConfiguration {
        PublisherDeliveryConfiguration(installerIdentity: installerIdentity, notaryProfile: notaryProfile,
                                       wine: wine, iscc: iscc, winePrefix: winePrefix)
    }

    private let cyan = Color(red: 0.13, green: 0.72, blue: 0.79)

    var body: some View {
        VStack(spacing: 0) {
            HStack(spacing: 12) {
                Image(nsImage: NSApplication.shared.applicationIconImage)
                    .resizable()
                    .frame(width: 46, height: 46)
                    .accessibilityHidden(true)
                VStack(alignment: .leading, spacing: 2) {
                    Text("LIBERTY MUSIC SOFTWARE")
                        .font(.system(size: 10, weight: .semibold)).tracking(1.6)
                        .foregroundStyle(.secondary)
                    Text("Liberty Library Studio")
                        .font(.system(size: 24, weight: .semibold))
                }
                Spacer()
            }
            .padding(.horizontal, 22)
            .padding(.vertical, 16)

            Divider()

            HStack(alignment: .top, spacing: 14) {
                sourcePanel
                    .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
                VStack(spacing: 14) {
                    metadataPanel
                    identityPanel
                    Spacer(minLength: 0)
                }
                .frame(width: 272)
            }
            .padding(18)
            .disabled(model.busy)

            Divider()
            footer
        }
        .frame(minWidth: 860, minHeight: 560)
        .onAppear { model.refreshKeys() }
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.didBecomeActiveNotification)) { _ in
            if !model.busy { model.refreshKeys() }
        }
        .sheet(item: $passwordAction) { action in
            PasswordSheet(creating: action.creatingIdentity, cancel: {
                passwordAction = nil
            }, submit: { password in
                passwordAction = nil
                switch action {
                case .createIdentity: model.createKeys(password: password)
                case .publish(let destination, let mode): model.build(to: destination, password: password, mode: mode, configuration: configuration)
                }
            })
        }
        .sheet(isPresented: $showDeliverySettings) { PublisherDeliverySettings() }
        .alert("Liberty Library Studio", isPresented: Binding(
            get: { model.errorMessage != nil },
            set: { if !$0 { model.errorMessage = nil } }
        )) {
            Button("Fermer") { model.errorMessage = nil }
        } message: {
            Text(model.errorMessage ?? "")
        }
    }

    private var sourcePanel: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                Label("Instruments SFZ", systemImage: "music.note.list")
                    .font(.headline)
                Spacer()
                if model.sourceFolder != nil {
                    Button("Changer de dossier…", action: chooseSource)
                        .controlSize(.small)
                }
            }
            if let source = model.sourceFolder {
                Label(source.lastPathComponent, systemImage: "folder")
                    .font(.subheadline)
                    .foregroundStyle(.secondary)
                    .lineLimit(1)
                    .truncationMode(.middle)
                    .help(source.path)
                Divider()
                if model.instruments.isEmpty {
                    Spacer()
                    Text(model.busy ? "Recherche des instruments…" : "Ce dossier ne contient aucun instrument SFZ.")
                        .font(.callout).foregroundStyle(.secondary)
                        .frame(maxWidth: .infinity).multilineTextAlignment(.center)
                    Spacer()
                } else {
                    HStack {
                        Text(selectionCount).font(.caption).foregroundStyle(.secondary)
                        Spacer()
                        Button(model.selected.count == model.instruments.count ? "Tout décocher" : "Tout cocher") {
                            model.selectAll(model.selected.count != model.instruments.count)
                        }
                        .controlSize(.small)
                    }
                    ScrollView {
                        LazyVStack(alignment: .leading, spacing: 0) {
                            ForEach(model.instruments, id: \.self) { path in
                                Toggle(isOn: Binding(
                                    get: { model.selected.contains(path) },
                                    set: { if $0 != model.selected.contains(path) { model.toggle(path) } }
                                )) {
                                    Text(verbatim: path)
                                        .lineLimit(1)
                                        .truncationMode(.middle)
                                        .frame(maxWidth: .infinity, alignment: .leading)
                                }
                                .toggleStyle(.checkbox)
                                .help(path)
                                .padding(.vertical, 6)
                                Divider()
                            }
                        }
                    }
                }
            } else {
                VStack(spacing: 12) {
                    Spacer()
                    Image(systemName: "folder.badge.plus")
                        .font(.system(size: 35, weight: .light))
                        .foregroundStyle(.secondary)
                        .accessibilityHidden(true)
                    Text("Dépose ton dossier de sons ici")
                        .font(.headline)
                    Text("Choisis le dossier qui contient les SFZ et leurs échantillons.")
                        .font(.callout).foregroundStyle(.secondary)
                        .multilineTextAlignment(.center)
                        .frame(maxWidth: 265)
                    Button("Choisir un dossier…", action: chooseSource)
                    Spacer()
                }
                .frame(maxWidth: .infinity, maxHeight: .infinity)
                .padding(12)
                .overlay {
                    RoundedRectangle(cornerRadius: 9)
                        .strokeBorder(style: StrokeStyle(lineWidth: 1, dash: [5, 4]))
                        .foregroundStyle(.secondary.opacity(0.35))
                        .allowsHitTesting(false)
                }
            }
        }
        .padding(16)
        .panelStyle()
        .overlay {
            if targeted {
                RoundedRectangle(cornerRadius: 12)
                    .stroke(cyan, lineWidth: 2)
                    .allowsHitTesting(false)
            }
        }
        .dropDestination(for: URL.self) { urls, _ in
            guard !model.busy else { return false }
            guard urls.count == 1, let url = urls.first, url.isFileURL,
                  (try? url.resourceValues(forKeys: [.isDirectoryKey]).isDirectory) == true else {
                model.errorMessage = "Dépose un seul dossier contenant les SFZ et leurs échantillons."
                return false
            }
            model.chooseSource(url)
            return true
        } isTargeted: { targeted = $0 }
    }

    private var selectionCount: String {
        let n = model.selected.count
        return "\(n) sur \(model.instruments.count) sélectionné\(n > 1 ? "s" : "")"
    }

    private var metadataPanel: some View {
        VStack(alignment: .leading, spacing: 11) {
            Label("Ta librairie", systemImage: "square.stack.3d.up").font(.headline)
            VStack(alignment: .leading, spacing: 4) {
                Text("Nom de la librairie").font(.callout)
                TextField("Ex. Piano de feutre", text: $model.title)
                    .accessibilityLabel("Nom de la librairie")
            }
            HStack {
                Text("Version").font(.callout)
                Spacer()
                TextField("1.0.0", text: $model.version)
                    .frame(width: 86)
                    .accessibilityLabel("Version de la librairie")
            }
            DisclosureGroup("Identifiant de la librairie", isExpanded: $advanced) {
                VStack(alignment: .leading, spacing: 5) {
                    TextField("piano-de-feutre", text: Binding(
                        get: { model.identifier }, set: { model.setCustomIdentifier($0) }
                    ))
                    .accessibilityLabel("Identifiant permanent")
                    Text("Garde le même identifiant pour les mises à jour.")
                        .font(.caption).foregroundStyle(.secondary)
                }
                .padding(.top, 4)
            }
            .font(.callout)
            if let message = model.validationMessage, !model.title.isEmpty {
                Label(message, systemImage: "exclamationmark.circle")
                    .font(.caption).foregroundStyle(.secondary)
                    .fixedSize(horizontal: false, vertical: true)
            }
        }
        .padding(15)
        .panelStyle()
    }

    private var identityPanel: some View {
        VStack(alignment: .leading, spacing: 9) {
            Label("Identité éditeur", systemImage: "key").font(.headline)
            switch model.keyStatus {
            case .ready:
                HStack {
                    Label("Éditeur reconnu sur ce Mac", systemImage: "checkmark.circle.fill")
                        .foregroundStyle(.green).font(.callout)
                    Spacer()
                    Menu {
                        Button("Exporter ma clé publique…", action: exportPublicKey)
                    } label: {
                        Image(systemName: "ellipsis.circle")
                    }
                    .menuStyle(.borderlessButton)
                    .fixedSize()
                    .accessibilityLabel("Options de l’identité éditeur")
                    .disabled(!model.canExport)
                }
            case .missing:
                Text("Crée ta clé une seule fois pour signer tes librairies.")
                    .font(.callout).foregroundStyle(.secondary)
                Button("Créer ma clé…") { passwordAction = .createIdentity }
            case .incomplete:
                Text("La paire de clés est incomplète. Restaure les fichiers de ta sauvegarde dans le dossier des clés.")
                    .font(.callout).foregroundStyle(.secondary)
                Button("Actualiser", action: model.refreshKeys)
            }
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .padding(15)
        .panelStyle()
    }

    private var footer: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack(spacing: 12) {
                if model.busy {
                    ProgressView().controlSize(.small)
                    Text(model.status.isEmpty ? "Préparation…" : model.status)
                        .font(.callout).lineLimit(2)
                } else if model.deliveryFolderURL != nil {
                    Label(model.commercialZipURL != nil ? "Pack commercial prêt" :
                            (model.notarized ? "PKG signé et notarisé" :
                             (model.windowsInstallerURL != nil ? "Installateur Windows créé" : "PKG de test non notarisé")),
                          systemImage: model.notarized || model.windowsInstallerURL != nil ? "checkmark.circle.fill" : "info.circle")
                        .font(.callout).foregroundStyle(model.notarized || model.windowsInstallerURL != nil ? Color.green : Color.secondary)
                    if let zip = model.commercialZipURL {
                        Button("Afficher le ZIP") { NSWorkspace.shared.activateFileViewerSelecting([zip]) }.buttonStyle(.link)
                    }
                    if let url = model.installerURL {
                        Button("Afficher le PKG") { NSWorkspace.shared.activateFileViewerSelecting([url]) }.buttonStyle(.link)
                    }
                    if let exe = model.windowsInstallerURL {
                        Button("Afficher l’EXE") { NSWorkspace.shared.activateFileViewerSelecting([exe]) }.buttonStyle(.link)
                    }
                    if let folder = model.windowsFolderURL {
                        Button("Dossier pour Windows") { NSWorkspace.shared.activateFileViewerSelecting([folder]) }.buttonStyle(.link)
                    }
                    if let folder = model.deliveryFolderURL {
                        Button("Livraison") { NSWorkspace.shared.open(folder) }.buttonStyle(.link)
                    }
                } else {
                    Text(model.status.isEmpty ? "Sélectionne les instruments à livrer." : model.status)
                        .font(.callout).foregroundStyle(.secondary).lineLimit(2)
                }
                Spacer(minLength: 0)
            }
            .font(.caption)

            HStack(spacing: 8) {
                Button("Créer l’installateur macOS") { chooseDestination(.mac) }
                    .disabled(!model.canBuild)
                Button("Créer l’installateur Windows") { chooseDestination(.windows) }
                    .disabled(!model.canBuild)
                Spacer(minLength: 0)
                Button("Créer le pack commercial complet") { chooseDestination(.commercial) }
                    .buttonStyle(.borderedProminent)
                    .disabled(!model.canBuild)
                Menu {
                    Button("Réglages de livraison…") { showDeliverySettings = true }
                    Divider()
                    Button("Créer un PKG de test (non notarisé)…") { chooseDestination(.test) }
                        .disabled(!model.canBuild)
                } label: { Image(systemName: "gearshape") }
                .fixedSize()
                .accessibilityLabel("Réglages de livraison")
                .disabled(model.busy)
            }
            .controlSize(.regular)
        }
        .padding(.horizontal, 18)
        .padding(.vertical, 12)
    }

    private func chooseSource() {
        let panel = NSOpenPanel()
        panel.title = "Dossier des sons"
        panel.prompt = "Choisir ce dossier"
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        panel.allowsMultipleSelection = false
        if let source = model.sourceFolder { panel.directoryURL = source.deletingLastPathComponent() }
        if panel.runModal() == .OK, let url = panel.url { model.chooseSource(url) }
    }

    private func chooseDestination(_ mode: PublisherDeliveryMode) {
        do { try configuration.validate(mode) }
        catch { showDeliverySettings = true; return }
        let panel = NSOpenPanel()
        panel.title = mode.title
        panel.message = "Choisis le dossier qui recevra la livraison."
        panel.prompt = "Utiliser ce dossier"
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        panel.canCreateDirectories = true
        panel.allowsMultipleSelection = false
        if panel.runModal() == .OK, let url = panel.url { passwordAction = .publish(url, mode) }
    }

    private func exportPublicKey() {
        let panel = NSSavePanel()
        panel.title = "Exporter la clé publique du lecteur"
        panel.prompt = "Exporter"
        panel.nameFieldStringValue = "PublisherPublicKey.pem"
        panel.canCreateDirectories = true
        if let pem = UTType(filenameExtension: "pem") { panel.allowedContentTypes = [pem] }
        if panel.runModal() == .OK, let url = panel.url { model.exportPublicKey(to: url) }
    }
}

private extension View {
    func panelStyle() -> some View {
        background(Color(nsColor: .controlBackgroundColor), in: RoundedRectangle(cornerRadius: 12))
            .overlay {
                RoundedRectangle(cornerRadius: 12)
                    .strokeBorder(Color(nsColor: .separatorColor).opacity(0.7), lineWidth: 1)
                    .allowsHitTesting(false)
            }
    }
}

private struct PasswordSheet: View {
    let creating: Bool
    let cancel: () -> Void
    let submit: (String) -> Void
    @State private var password = ""
    @State private var confirmation = ""
    @FocusState private var focus: Bool

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            Label(creating ? "Créer ma clé éditeur" : "Signer ma librairie", systemImage: "key")
                .font(.title2.weight(.semibold))
            Text(creating ? "Choisis un mot de passe d’au moins quatre caractères et garde-le pour signer tes prochaines librairies."
                          : "Saisis le mot de passe choisi lors de la création de ta clé éditeur.")
                .font(.callout).foregroundStyle(.secondary)
                .fixedSize(horizontal: false, vertical: true)
            SecureField(creating ? "Choisir un mot de passe" : "Mot de passe de la clé", text: $password)
                .focused($focus)
            if creating {
                SecureField("Confirmer le mot de passe", text: $confirmation)
                if !confirmation.isEmpty && password != confirmation {
                    Text("Les deux mots de passe doivent correspondre.")
                        .font(.caption).foregroundStyle(.secondary)
                }
            }
            HStack {
                Spacer()
                Button("Annuler") { clear(); cancel() }.keyboardShortcut(.cancelAction)
                Button(creating ? "Créer ma clé" : "Lancer la création") {
                    let value = password
                    clear()
                    submit(value)
                }
                .keyboardShortcut(.defaultAction)
                .disabled(password.isEmpty || (creating && (password.utf8.count < 4 || password != confirmation)))
            }
        }
        .padding(24)
        .frame(width: 400)
        .onAppear { focus = true }
    }

    private func clear() {
        password = ""
        confirmation = ""
    }
}

private struct PublisherDeliverySettings: View {
    @Environment(\.dismiss) private var dismiss
    @AppStorage("delivery.installerIdentity") private var installerIdentity = ""
    @AppStorage("delivery.notaryProfile") private var profile = ""
    @AppStorage("delivery.wine") private var wine = ""
    @AppStorage("delivery.iscc") private var iscc = ""
    @AppStorage("delivery.winePrefix") private var winePrefix = ""
    @State private var keyPath = ""
    @State private var keyID = ""
    @State private var issuer = ""
    @State private var registerProfile = false
    @State private var busy = false
    @State private var feedback = ""

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            Text("Réglages de livraison").font(.title2.weight(.semibold))
            Text("Configuration initiale, à conserver pour les prochaines banques.")
                .font(.callout).foregroundStyle(.secondary)
            ScrollView {
                VStack(alignment: .leading, spacing: 12) {
                    GroupBox("macOS · Liberty Release Center") {
                        VStack(alignment: .leading, spacing: 7) {
                            Text("Certificat Developer ID Installer").font(.caption)
                            TextField("Developer ID Installer: Nom (TEAMID)", text: $installerIdentity)
                            Button("Ouvrir Trousseaux d’accès") {
                                NSWorkspace.shared.open(URL(fileURLWithPath: "/System/Library/CoreServices/Applications/Keychain Access.app"))
                            }.buttonStyle(.link)
                            Text("Nom du profil Apple dans le Trousseau").font(.caption)
                            TextField("Liberty-Release-Center", text: $profile)
                            DisclosureGroup("Créer un profil avec une clé API Apple…", isExpanded: $registerProfile) {
                                VStack(alignment: .leading, spacing: 7) {
                                    pathRow("Clé API .p8", value: $keyPath, directories: false)
                                    TextField("Identifiant de la clé (Key ID)", text: $keyID)
                                    TextField("Identifiant de l’émetteur (Issuer ID)", text: $issuer)
                                    Button("Enregistrer dans le Trousseau", action: storeProfile)
                                        .disabled(busy || profile.isEmpty || keyPath.isEmpty || keyID.isEmpty || issuer.isEmpty)
                                    if busy { ProgressView().controlSize(.small) }
                                    if !feedback.isEmpty { Text(feedback).font(.caption).textSelection(.enabled) }
                                }.padding(.top, 5)
                            }
                            Text("Importe le certificat avec sa clé privée dans le Trousseau. Les secrets GitHub du Release Center ne sont pas copiés sur le Mac. La banque est envoyée uniquement au service Apple pour validation.")
                                .font(.caption).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
                        }.padding(6)
                    }
                    GroupBox("Windows x64 · Inno Setup sur Mac") {
                        VStack(alignment: .leading, spacing: 7) {
                            pathRow("Exécutable Wine", value: $wine, directories: false)
                            pathRow("Compilateur ISCC.exe", value: $iscc, directories: false)
                            pathRow("Préfixe Wine (facultatif)", value: $winePrefix, directories: true)
                            Text("Installe Wine compatible Apple Silicon et Inno Setup 6.3 ou ultérieur dans ce même préfixe. Si Wine utilise Rosetta, installe-la également. Aucun PC n’est nécessaire après cette configuration.")
                                .font(.caption).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
                            HStack {
                                Link("Wine", destination: URL(string: "https://www.winehq.org/")!)
                                Link("Inno Setup", destination: URL(string: "https://jrsoftware.org/isdl.php")!)
                            }.font(.caption)
                        }.padding(6)
                    }
                }.disabled(busy)
            }
            HStack {
                Spacer()
                Button("Fermer") { dismiss() }.keyboardShortcut(.defaultAction).disabled(busy)
            }
        }
        .padding(22)
        .frame(width: 580, height: 620)
        .interactiveDismissDisabled(busy)
        .onAppear {
            if profile.isEmpty { profile = "Liberty-Release-Center" }
            if wine.isEmpty {
                wine = ["/opt/homebrew/bin/wine", "/usr/local/bin/wine", "/Applications/Wine Stable.app/Contents/Resources/wine/bin/wine"]
                    .first(where: FileManager.default.isExecutableFile(atPath:)) ?? ""
            }
            if iscc.isEmpty {
                let root = winePrefix.isEmpty ? FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent(".wine").path : winePrefix
                let candidates = [root + "/drive_c/Program Files (x86)/Inno Setup 6/ISCC.exe",
                                  root + "/drive_c/Program Files/Inno Setup 6/ISCC.exe"]
                iscc = candidates.first(where: FileManager.default.isReadableFile(atPath:)) ?? ""
            }
        }
    }

    private func pathRow(_ title: String, value: Binding<String>, directories: Bool) -> some View {
        VStack(alignment: .leading, spacing: 3) {
            Text(title).font(.caption)
            HStack {
                TextField("Chemin sur ce Mac", text: value)
                Button("Choisir…") {
                    let panel = NSOpenPanel()
                    panel.canChooseFiles = !directories
                    panel.canChooseDirectories = directories
                    panel.allowsMultipleSelection = false
                    if panel.runModal() == .OK, let url = panel.url { value.wrappedValue = url.path }
                }
            }
        }
    }

    private func storeProfile() {
        busy = true
        feedback = "Validation auprès d’Apple…"
        let args = ["notarytool", "store-credentials", profile, "--key", keyPath, "--key-id", keyID, "--issuer", issuer]
        Task {
            let result = await Task.detached(priority: .userInitiated) {
                try PublisherProcess.run(URL(fileURLWithPath: "/usr/bin/xcrun"), args)
            }.result
            busy = false
            switch result {
            case .success(let value) where value.status == 0:
                feedback = "Profil Apple enregistré dans le Trousseau."
                keyPath = ""; keyID = ""; issuer = ""
            case .success(let value): feedback = "Profil non enregistré : " + value.output
            case .failure(let error): feedback = error.localizedDescription
            }
        }
    }
}
