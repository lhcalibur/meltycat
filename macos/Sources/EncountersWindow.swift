import AppKit

// The crab standing on a window's top edge, drawn by its own renderer.
final class CrabPreview: NSView {
    static let scale: CGFloat = 2.6

    override var isFlipped: Bool { true }
    override var intrinsicContentSize: NSSize {
        NSSize(width: CrabRenderer.footprint.width * Self.scale + 24, height: CrabRenderer.footprint.height * Self.scale + 22)
    }

    override func draw(_ dirtyRect: NSRect) {
        guard let g = NSGraphicsContext.current?.cgContext else { return }
        g.clip(to: bounds)
        let size = CrabRenderer.footprint
        let ledgeTop = 8 + size.height * Self.scale
        let ledge = CGRect(x: 0, y: ledgeTop, width: bounds.width, height: bounds.height)
        g.addPath(CGPath(roundedRect: ledge, cornerWidth: 6, cornerHeight: 6, transform: nil))
        g.setFillColor(NSColor.windowBackgroundColor.blended(withFraction: 0.5, of: .gray)?.cgColor ?? .white)
        g.fillPath()
        g.translateBy(x: (bounds.width - size.width * Self.scale) / 2, y: 8)
        g.scaleBy(x: Self.scale, y: Self.scale)
        // The renderer puts the footprint's left edge at -distance - width and its bottom on the cat's corner.
        g.translateBy(x: 0, y: size.height - CGFloat(CatGeometry.cornerY))
        CrabRenderer.draw(in: g, distance: -size.width, walk: 0, blink: 0, alpha: 1)
    }
}

final class EncountersWindowController: NSObject, NSWindowDelegate {
    var onToggle: (() -> Void)?
    // Whether Encounters is on, and its runtime; nil when off, so an open window never reads the signal directory.
    var state: (() -> (enabled: Bool, runtime: EncounterRuntime?))?

    private let window: NSWindow
    private let preview = CrabPreview()
    private let name = NSTextField(labelWithString: "")
    private let summary = NSTextField(wrappingLabelWithString: "")
    private let toggle = NSSwitch()
    private let status = NSTextField(wrappingLabelWithString: "")
    private let copyGuide = NSButton(title: "", target: nil, action: nil)
    private var refresh: Timer?
    private var restoreTitle: Timer?

    override init() {
        let content = NSView(frame: NSRect(x: 0, y: 0, width: 460, height: 210))
        window = NSWindow(contentRect: content.frame, styleMask: [.titled, .closable], backing: .buffered, defer: false)
        window.isReleasedWhenClosed = false
        window.contentView = content
        super.init()
        window.delegate = self

        name.font = .boldSystemFont(ofSize: NSFont.systemFontSize + 1)
        summary.textColor = .secondaryLabelColor
        summary.isSelectable = false
        status.isSelectable = true
        toggle.target = self
        toggle.action = #selector(switched)
        copyGuide.target = self
        copyGuide.action = #selector(copyInstallGuide)

        let heading = NSStackView(views: [name, NSView(), toggle])
        heading.distribution = .fill
        let words = NSStackView(views: [heading, summary])
        words.orientation = .vertical
        words.alignment = .leading
        words.spacing = 6
        let top = NSStackView(views: [preview, words])
        top.alignment = .top
        top.spacing = 14
        let stack = NSStackView(views: [top, status, copyGuide])
        stack.orientation = .vertical
        stack.alignment = .leading
        stack.spacing = 16
        stack.edgeInsets = NSEdgeInsets(top: 18, left: 20, bottom: 20, right: 20)
        stack.translatesAutoresizingMaskIntoConstraints = false
        content.addSubview(stack)
        NSLayoutConstraint.activate([
            stack.leadingAnchor.constraint(equalTo: content.leadingAnchor),
            stack.trailingAnchor.constraint(equalTo: content.trailingAnchor),
            stack.topAnchor.constraint(equalTo: content.topAnchor),
            stack.bottomAnchor.constraint(equalTo: content.bottomAnchor),
            summary.widthAnchor.constraint(equalToConstant: 290),
            heading.widthAnchor.constraint(equalToConstant: 290),
            status.widthAnchor.constraint(equalToConstant: 420),
        ])
    }

    func show() {
        let text = Settings.language.encountersText
        window.title = text.menuTitle.trimmingCharacters(in: CharacterSet(charactersIn: "…."))
        name.stringValue = text.name
        summary.stringValue = text.description
        copyGuide.title = text.copyGuide
        update()
        window.layoutIfNeeded()
        window.setContentSize(window.contentView?.fittingSize ?? window.frame.size)
        if !window.isVisible { window.center() }
        NSApp.activate(ignoringOtherApps: true)
        window.makeKeyAndOrderFront(nil)
        // As often as the reader looks at the signals.
        refresh?.invalidate()
        refresh = Timer.scheduledTimer(withTimeInterval: EncounterRuntime.pollInterval, repeats: true) { [weak self] _ in
            self?.update()
        }
    }

    func update() {
        guard let (enabled, runtime) = state?() else { return }
        toggle.state = enabled ? .on : .off
        status.stringValue = EncounterRuntime.statusLines(
            Settings.language.encountersText, enabled: enabled, visit: runtime?.visit ?? .none,
            heard: runtime?.lastHeard, now: Date().timeIntervalSince1970).joined(separator: "\n")
    }

    func windowWillClose(_ notification: Notification) {
        refresh?.invalidate()
        refresh = nil
    }

    @objc private func copyInstallGuide() {
        guard let encounters = Bundle.main.resourceURL?.appendingPathComponent("encounters"),
              let guide = EncounterRuntime.guide(in: encounters) else { return }
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString(guide, forType: .string)
        copyGuide.title = Settings.language.encountersText.copied
        restoreTitle?.invalidate()
        restoreTitle = Timer.scheduledTimer(withTimeInterval: 2, repeats: false) { [weak self] _ in
            self?.copyGuide.title = Settings.language.encountersText.copyGuide
        }
    }

    @objc private func switched() {
        onToggle?()
        update()
    }
}
