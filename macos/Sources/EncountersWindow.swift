import AppKit
import UniformTypeIdentifiers

// A small picture of an encounter for its row: the crab by its own renderer, an imported asset by its shapes.
final class EncounterThumbnail: NSView {
    enum Look { case crab, asset(EncounterSpec.Asset), none }

    static let size = NSSize(width: 56, height: 44)
    var look = Look.none { didSet { needsDisplay = true } }

    override var isFlipped: Bool { true }
    override var intrinsicContentSize: NSSize { Self.size }

    override func draw(_ dirtyRect: NSRect) {
        guard let g = NSGraphicsContext.current?.cgContext else { return }
        g.clip(to: bounds)
        g.addPath(CGPath(roundedRect: bounds, cornerWidth: 8, cornerHeight: 8, transform: nil))
        g.setFillColor(NSColor.quaternaryLabelColor.withAlphaComponent(0.12).cgColor)
        g.fillPath()
        switch look {
        case .crab:
            let size = CrabRenderer.footprint, scale = min(40 / size.width, 30 / size.height)
            g.translateBy(x: (bounds.width - size.width * scale) / 2, y: (bounds.height - size.height * scale) / 2)
            g.scaleBy(x: scale, y: scale)
            // The renderer puts the footprint's left edge at -distance - width and its bottom on the cat's corner.
            g.translateBy(x: 0, y: size.height - CGFloat(CatGeometry.cornerY))
            CrabRenderer.draw(in: g, distance: -size.width, walk: 0, blink: 0, alpha: 1)
        case .asset(let asset):
            let scale = min(30 / asset.size.width, 30 / asset.size.height, 2)
            g.translateBy(x: bounds.midX, y: bounds.midY)
            g.scaleBy(x: scale, y: scale)
            ScriptedRenderer.draw(asset, ScriptedPlayer.Shown(center: .zero, opacity: 1), in: g)
        case .none:
            let image = NSImage(systemSymbolName: "sparkles", accessibilityDescription: nil)
            image?.draw(in: bounds.insetBy(dx: 18, dy: 12))
        }
    }
}

// Rows separated by hairlines inside one rounded box, like a grouped list in System Settings.
final class GroupBox: NSView {
    let stack = NSStackView()

    init() {
        super.init(frame: .zero)
        wantsLayer = true
        layer?.cornerRadius = 10
        layer?.borderWidth = 1
        stack.orientation = .vertical
        stack.alignment = .leading
        stack.spacing = 0
        stack.translatesAutoresizingMaskIntoConstraints = false
        addSubview(stack)
        NSLayoutConstraint.activate([
            stack.leadingAnchor.constraint(equalTo: leadingAnchor),
            stack.trailingAnchor.constraint(equalTo: trailingAnchor),
            stack.topAnchor.constraint(equalTo: topAnchor),
            stack.bottomAnchor.constraint(equalTo: bottomAnchor),
        ])
    }

    required init?(coder: NSCoder) { nil }

    override func updateLayer() {
        layer?.backgroundColor = NSColor.controlBackgroundColor.cgColor
        layer?.borderColor = NSColor.separatorColor.cgColor
    }

    func set(_ rows: [NSView]) {
        stack.arrangedSubviews.forEach { $0.removeFromSuperview() }
        for (index, row) in rows.enumerated() {
            if index > 0 {
                // Indented past the thumbnails.
                let holder = NSView()
                let line = NSBox()
                line.boxType = .separator
                line.translatesAutoresizingMaskIntoConstraints = false
                holder.addSubview(line)
                NSLayoutConstraint.activate([
                    line.leadingAnchor.constraint(equalTo: holder.leadingAnchor, constant: 80),
                    line.trailingAnchor.constraint(equalTo: holder.trailingAnchor),
                    line.centerYAnchor.constraint(equalTo: holder.centerYAnchor),
                    holder.heightAnchor.constraint(equalToConstant: 1),
                ])
                stack.addArrangedSubview(holder)
                holder.widthAnchor.constraint(equalTo: stack.widthAnchor).isActive = true
            }
            stack.addArrangedSubview(row)
            row.widthAnchor.constraint(equalTo: stack.widthAnchor).isActive = true
        }
    }
}

final class EncountersWindowController: NSObject, NSWindowDelegate {
    var onToggle: (() -> Void)?
    // Whether the crab is on, and its runtime; nil when off, so an open window never reads the signal directory.
    var state: (() -> (enabled: Bool, runtime: EncounterRuntime?))?
    var canPlay: (() -> Bool)?
    var onTry: ((EncounterSpec) -> Void)?
    var onWorksChanged: (() -> Void)?
    // Ends the Encounter with this id at once if it is on stage: switched off, removed or updated.
    var onCancel: ((String) -> Void)?

    private let window: NSWindow
    private let intro = NSTextField(wrappingLabelWithString: "")
    private let importButton = NSButton(title: "", target: nil, action: nil)
    private let pasteButton = NSButton(title: "", target: nil, action: nil)
    private let list = GroupBox()
    private lazy var zone = DropZone(buttons: [importButton, pasteButton])
    private let message = NSTextField(wrappingLabelWithString: "")
    private var crabStatus = NSTextField(labelWithString: "")
    private var crabSwitch = NSSwitch()
    private var crabGuide = NSButton()
    private var tryButtons: [NSButton] = []
    private var shown: [String]?
    private var refresh: Timer?
    private var restoreGuide: Timer?

    static let width: CGFloat = 520

    override init() {
        let content = DropView(frame: NSRect(x: 0, y: 0, width: Self.width, height: 300))
        window = NSWindow(contentRect: content.frame, styleMask: [.titled, .closable], backing: .buffered, defer: false)
        window.isReleasedWhenClosed = false
        window.contentView = content
        super.init()
        window.delegate = self

        intro.textColor = .secondaryLabelColor
        intro.isSelectable = false
        for (button, action) in [(importButton, #selector(chooseFile)), (pasteButton, #selector(paste))] {
            button.bezelStyle = .rounded
            button.target = self
            button.action = action
        }
        message.font = .systemFont(ofSize: NSFont.smallSystemFontSize)
        message.isSelectable = true

        let stack = NSStackView(views: [intro, list, zone, message])
        stack.orientation = .vertical
        stack.alignment = .leading
        stack.spacing = 14
        stack.edgeInsets = NSEdgeInsets(top: 18, left: 20, bottom: 18, right: 20)
        stack.translatesAutoresizingMaskIntoConstraints = false
        content.addSubview(stack)
        let inner = Self.width - 40
        NSLayoutConstraint.activate([
            stack.leadingAnchor.constraint(equalTo: content.leadingAnchor),
            stack.trailingAnchor.constraint(equalTo: content.trailingAnchor),
            stack.topAnchor.constraint(equalTo: content.topAnchor),
            stack.bottomAnchor.constraint(equalTo: content.bottomAnchor),
            intro.widthAnchor.constraint(equalToConstant: inner),
            list.widthAnchor.constraint(equalToConstant: inner),
            zone.widthAnchor.constraint(equalToConstant: inner),
            message.widthAnchor.constraint(equalToConstant: inner),
        ])
        content.onData = { [weak self] in self?.importData($0) }
        content.onPaste = { [weak self] in self?.paste() }
        content.onHover = { [weak self] in self?.zone.lit = $0 }
    }

    // Fills the window without showing it.
    func prepare() {
        let text = Settings.language.encountersText, words = worksText
        window.title = text.menuTitle.trimmingCharacters(in: CharacterSet(charactersIn: "…."))
        intro.stringValue = words.intro
        importButton.title = Settings.language.skinText.chooseFile
        pasteButton.title = Settings.language.skinText.paste
        zone.hint.stringValue = words.dropHint
        if !window.isVisible { message.stringValue = "" }
        shown = nil
        update()
        fit()
    }

    func show() {
        prepare()
        if !window.isVisible { window.center() }
        NSApp.activate(ignoringOtherApps: true)
        window.makeKeyAndOrderFront(nil)
        // As often as the reader looks at the signals.
        refresh?.invalidate()
        refresh = Timer.scheduledTimer(withTimeInterval: EncounterRuntime.pollInterval, repeats: true) { [weak self] _ in
            self?.update()
        }
    }

    var contentView: NSView? { window.contentView }

    // The window the cat may sit on while it is in front: not while a sheet or panel covers it.
    var perchWindow: NSWindow? { window.isVisible && window.isKeyWindow ? window : nil }

    private func fit() {
        window.layoutIfNeeded()
        window.setContentSize(window.contentView?.fittingSize ?? window.frame.size)
    }

    private var library: EncounterLibrary? { EncounterLibrary.standard }

    func update() {
        guard let (enabled, runtime) = state?() else { return }
        let works = library?.list() ?? []
        let ids = works.map { "\($0.id)@\($0.version)" }
        if ids != shown {
            shown = ids
            rebuild(works)
        }
        crabSwitch.state = enabled ? .on : .off
        let lines = EncounterRuntime.statusLines(Settings.language.encountersText, enabled: enabled,
                                                 visit: runtime?.visit ?? .none, heard: runtime?.lastHeard,
                                                 now: Date().timeIntervalSince1970)
        // The first line only repeats the switch when the crab is simply on.
        let visit: EncounterRuntime.Visit = runtime?.visit ?? EncounterRuntime.Visit.none
        crabStatus.stringValue = enabled ? lines.dropFirst(visit == EncounterRuntime.Visit.none ? 1 : 0)
            .joined(separator: " · ") : ""
        crabStatus.isHidden = crabStatus.stringValue.isEmpty
        refreshTry()
    }

    func refreshTry() {
        let free = canPlay?() ?? false
        tryButtons.forEach { $0.isEnabled = free }
    }

    private func rebuild(_ works: [EncounterSpec]) {
        let text = Settings.language.encountersText, words = worksText, language = Settings.language.setting
        tryButtons = []
        crabSwitch = NSSwitch()
        crabSwitch.target = self
        crabSwitch.action = #selector(switchedCrab)
        crabStatus = small("", color: .tertiaryLabelColor)
        crabGuide = linkButton(text.copyGuide, #selector(copyInstallGuide))
        let crab = BuiltInEncounters.crab
        var rows = [row(look: .crab, name: crab?.name(for: language) ?? "", badge: words.builtIn, details: [
            small(crab?.description(for: language) ?? "", color: .secondaryLabelColor), crabStatus, crabGuide,
        ], actions: [], toggle: crabSwitch)]
        let builtIns = BuiltInEncounters.scripted
        let imported = works.sorted { $0.name(for: language).localizedStandardCompare($1.name(for: language)) == .orderedAscending }
        for spec in builtIns + imported {
            let builtIn = builtIns.contains { $0.id == spec.id }
            let toggle = NSSwitch()
            toggle.state = Settings.encounterEnabled(spec.id) ? .on : .off
            toggle.identifier = NSUserInterfaceItemIdentifier(spec.id)
            toggle.target = self
            toggle.action = #selector(switchedWork(_:))
            let tryIt = iconButton("play.circle", words.tryButton, #selector(tryWork(_:)), spec.id)
            tryButtons.append(tryIt)
            let remove = builtIn ? nil : iconButton("trash", words.removeButton, #selector(removeWork(_:)), spec.id)
            var details = [small(words.trigger(spec.trigger), color: .tertiaryLabelColor)]
            let about = spec.description(for: language)
            if !about.isEmpty { details.insert(small(about, color: .secondaryLabelColor), at: 0) }
            rows.append(row(look: spec.asset.map(EncounterThumbnail.Look.asset) ?? .none, name: spec.name(for: language),
                            badge: builtIn ? words.builtIn : words.by(spec.author, spec.version), details: details,
                            actions: [tryIt] + (remove.map { [$0] } ?? []),
                            toggle: toggle))
        }
        list.set(rows)
        fit()
    }

    private func row(look: EncounterThumbnail.Look, name: String, badge: String, details: [NSView], actions: [NSButton],
                     toggle: NSSwitch) -> NSView {
        let thumbnail = EncounterThumbnail()
        thumbnail.look = look
        let title = NSTextField(labelWithString: name)
        title.font = .systemFont(ofSize: NSFont.systemFontSize, weight: .semibold)
        let tag = small(badge, color: .tertiaryLabelColor)
        let titleLine = NSStackView(views: [title, tag])
        titleLine.spacing = 6
        titleLine.alignment = .firstBaseline
        let words = NSStackView(views: [titleLine] + details)
        words.orientation = .vertical
        words.alignment = .leading
        words.spacing = 3
        for detail in details where detail is NSTextField {
            detail.widthAnchor.constraint(lessThanOrEqualToConstant: 300).isActive = true
        }
        let controls = NSStackView(views: actions + [toggle])
        controls.spacing = 10
        let line = NSStackView(views: [thumbnail, words, NSView(), controls])
        line.alignment = .centerY
        line.spacing = 12
        line.edgeInsets = NSEdgeInsets(top: 12, left: 12, bottom: 12, right: 14)
        thumbnail.setContentHuggingPriority(.required, for: .horizontal)
        controls.setContentHuggingPriority(.required, for: .horizontal)
        return line
    }

    private func small(_ text: String, color: NSColor) -> NSTextField {
        let field = NSTextField(wrappingLabelWithString: text)
        field.font = .systemFont(ofSize: NSFont.smallSystemFontSize)
        field.textColor = color
        field.isSelectable = false
        return field
    }

    private func linkButton(_ title: String, _ action: Selector) -> NSButton {
        let button = NSButton(title: title, target: self, action: action)
        button.isBordered = false
        button.contentTintColor = .linkColor
        button.font = .systemFont(ofSize: NSFont.smallSystemFontSize)
        return button
    }

    private func iconButton(_ symbol: String, _ label: String, _ action: Selector, _ id: String) -> NSButton {
        let image = NSImage(systemSymbolName: symbol, accessibilityDescription: label) ?? NSImage()
        let button = NSButton(image: image, target: self, action: action)
        button.isBordered = false
        button.toolTip = label
        button.identifier = NSUserInterfaceItemIdentifier(id)
        button.symbolConfiguration = NSImage.SymbolConfiguration(pointSize: 15, weight: .regular)
        button.contentTintColor = .secondaryLabelColor
        return button
    }

    func windowWillClose(_ notification: Notification) {
        refresh?.invalidate()
        refresh = nil
    }

    private func say(_ text: String, error: Bool = false) {
        message.textColor = error ? .systemRed : .secondaryLabelColor
        message.stringValue = text
        fit()
    }

    @objc private func copyInstallGuide() {
        guard let encounters = Bundle.main.resourceURL?.appendingPathComponent("encounters"),
              let guide = EncounterRuntime.guide(in: encounters) else { return }
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString(guide, forType: .string)
        crabGuide.title = Settings.language.encountersText.copied
        restoreGuide?.invalidate()
        restoreGuide = Timer.scheduledTimer(withTimeInterval: 2, repeats: false) { [weak self] _ in
            self?.crabGuide.title = Settings.language.encountersText.copyGuide
        }
    }

    @objc private func switchedCrab() {
        onToggle?()
        update()
    }

    private func spec(_ sender: NSView) -> EncounterSpec? {
        (BuiltInEncounters.scripted + (library?.list() ?? [])).first { $0.id == sender.identifier?.rawValue }
    }

    @objc private func switchedWork(_ sender: NSSwitch) {
        guard let id = sender.identifier?.rawValue else { return }
        Settings.setEncounterEnabled(id, sender.state == .on)
        if sender.state == .off { onCancel?(id) }
        onWorksChanged?()
    }

    @objc private func tryWork(_ sender: NSButton) {
        guard let spec = spec(sender) else { return }
        onTry?(spec)
        update()
    }

    @objc private func removeWork(_ sender: NSButton) {
        guard let spec = spec(sender) else { return }
        let words = worksText, name = spec.name(for: Settings.language.setting)
        let alert = NSAlert()
        alert.messageText = words.removeTitle(name)
        alert.addButton(withTitle: words.removeButton)
        alert.addButton(withTitle: words.cancel)
        alert.beginSheetModal(for: window) { [weak self] answer in
            guard answer == .alertFirstButtonReturn, let self else { return }
            onCancel?(spec.id)
            library?.remove(spec.id)
            Settings.setEncounterEnabled(spec.id, nil)
            onWorksChanged?()
            say(words.removed(name))
            update()
        }
    }

    @objc private func paste() {
        guard let data = DropView.data(from: .general) else { return }
        importData(data)
    }

    @objc private func chooseFile() {
        let panel = NSOpenPanel()
        panel.allowsMultipleSelection = false
        panel.canChooseDirectories = false
        panel.allowedContentTypes = [UTType(exportedAs: "io.github.viztopia.meltycat.encounter")]
        panel.beginSheetModal(for: window) { [weak self] answer in
            guard answer == .OK, let url = panel.url, let self else { return }
            let size = (try? url.resourceValues(forKeys: [.fileSizeKey]))?.fileSize ?? Int.max
            let data = size <= EncounterMetadata.maxBytes ? try? Data(contentsOf: url) : nil
            DispatchQueue.main.async { self.importData(data ?? Data(count: EncounterMetadata.maxBytes + 1)) }
        }
    }

    func importData(_ data: Data) {
        guard let library else { return }
        let words = worksText
        let spec: EncounterSpec
        do { spec = try EncounterSpec.parse(data) } catch {
            say(words.refused + Settings.language.colon + "\(error)", error: true)
            return
        }
        let name = spec.name(for: Settings.language.setting)
        let commit = { [weak self] in
            guard let self else { return }
            do {
                onCancel?(spec.id)
                if try library.install(data) == .added { Settings.setEncounterEnabled(spec.id, true) }
                say(words.imported(name))
            } catch {
                say(words.refused + Settings.language.colon + "\(error)", error: true)
            }
            onWorksChanged?()
            update()
        }
        guard library.existing(data) != nil else { return commit() }
        let alert = NSAlert()
        alert.messageText = words.updateTitle(name, spec.version)
        alert.addButton(withTitle: words.update)
        alert.addButton(withTitle: words.cancel)
        alert.beginSheetModal(for: window) { answer in
            if answer == .alertFirstButtonReturn { commit() }
        }
    }
}

// Prototype wording for imported encounters; the full table joins Localization.swift once the format settles.
struct WorksText {
    var intro, dropHint, builtIn, tryButton, removeButton, refused, update, cancel, trash: String
    var byFormat, removeFormat, removedFormat, importedFormat, updateFormat: String

    func by(_ author: String, _ version: String) -> String {
        byFormat.replacingOccurrences(of: "{author}", with: author).replacingOccurrences(of: "{version}", with: version)
    }
    func trigger(_ trigger: EncounterSpec.Trigger) -> String {
        switch trigger { case .trash: trash }
    }
    func removeTitle(_ name: String) -> String { removeFormat.replacingOccurrences(of: "{name}", with: name) }
    func removed(_ name: String) -> String { removedFormat.replacingOccurrences(of: "{name}", with: name) }
    func imported(_ name: String) -> String { importedFormat.replacingOccurrences(of: "{name}", with: name) }
    func updateTitle(_ name: String, _ version: String) -> String {
        updateFormat.replacingOccurrences(of: "{name}", with: name).replacingOccurrences(of: "{version}", with: version)
    }
}

var worksText: WorksText {
    Settings.language.setting.hasPrefix("zh")
        ? WorksText(intro: "小猫在桌面上会遇到的小事。每件可以单独开关。",
                    dropHint: "把际遇文件拖到这里，或粘贴它的内容", builtIn: "内置", tryButton: "试一下",
                    removeButton: "卸载", refused: "无法导入", update: "更新", cancel: "取消",
                    trash: "把文件移到废纸篓时", byFormat: "{author} · {version}", removeFormat: "卸载「{name}」？",
                    removedFormat: "已卸载「{name}」", importedFormat: "已导入「{name}」",
                    updateFormat: "用 {version} 更新「{name}」？")
        : WorksText(intro: "Little things that happen to your cat on the desktop. Each can be switched on or off.",
                    dropHint: "Drop an encounter file here, or paste its text",
                    builtIn: "Built in", tryButton: "Try", removeButton: "Remove", refused: "Couldn't import",
                    update: "Update", cancel: "Cancel", trash: "When you move a file to the Trash",
                    byFormat: "{author} · {version}", removeFormat: "Remove “{name}”?", removedFormat: "Removed “{name}”",
                    importedFormat: "Imported “{name}”", updateFormat: "Update “{name}” to {version}?")
}
