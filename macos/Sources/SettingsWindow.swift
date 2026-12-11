import AppKit
import ServiceManagement

// One small window for the settings that used to be menu items, so the menu keeps to cats, Encounters and music.
// The cat sits on this window while it is in front, so the size slider shows its effect on the cat itself.
final class SettingsWindowController: NSObject, NSWindowDelegate {
    var onSize: (() -> Void)?
    var onLanguage: (() -> Void)?
    var onPoof: (() -> Void)?
    var onLogin: (() -> Void)?

    private let window: NSWindow
    private let sizeLabel = NSTextField(labelWithString: "")
    private let slider = NSSlider(value: 1, minValue: Double(CatSize.range.lowerBound),
                                  maxValue: Double(CatSize.range.upperBound), target: nil, action: nil)
    private let sizeValue = NSTextField(labelWithString: "")
    private let poofLabel = NSTextField(labelWithString: "")
    private let poofPopup = NSPopUpButton()
    private let languageLabel = NSTextField(labelWithString: "")
    private let languagePopup = NSPopUpButton()
    private let login = NSButton(checkboxWithTitle: "", target: nil, action: nil)
    private let updates = NSButton(checkboxWithTitle: "", target: nil, action: nil)

    override init() {
        window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 420, height: 200), styleMask: [.titled, .closable],
                          backing: .buffered, defer: false)
        window.isReleasedWhenClosed = false
        super.init()
        window.delegate = self

        slider.numberOfTickMarks = CatSize.ticks.count
        slider.isContinuous = true
        slider.target = self
        slider.action = #selector(sizeChanged)
        sizeValue.font = .monospacedDigitSystemFont(ofSize: NSFont.systemFontSize, weight: .regular)
        sizeValue.alignment = .right
        poofPopup.target = self
        poofPopup.action = #selector(poofChanged)
        languagePopup.target = self
        languagePopup.action = #selector(languageChanged)
        login.target = self
        login.action = #selector(loginChanged)
        updates.target = self
        updates.action = #selector(updatesChanged)
        for label in [sizeLabel, poofLabel, languageLabel] { label.alignment = .right }

        let sizeRow = NSStackView(views: [slider, sizeValue])
        sizeRow.spacing = 10
        let rows: [[NSView]] = [
            [sizeLabel, sizeRow],
            [poofLabel, poofPopup],
            [languageLabel, languagePopup],
            [NSGridCell.emptyContentView, login],
            [NSGridCell.emptyContentView, updates],
        ]
        let grid = NSGridView(views: rows)
        grid.rowSpacing = 12
        grid.columnSpacing = 10
        grid.column(at: 0).xPlacement = .trailing
        grid.rowAlignment = .firstBaseline
        grid.row(at: 0).yPlacement = .center
        grid.cell(for: sizeRow)?.yPlacement = .center
        grid.translatesAutoresizingMaskIntoConstraints = false
        let content = NSView()
        content.addSubview(grid)
        NSLayoutConstraint.activate([
            grid.leadingAnchor.constraint(equalTo: content.leadingAnchor, constant: 24),
            grid.trailingAnchor.constraint(equalTo: content.trailingAnchor, constant: -24),
            grid.topAnchor.constraint(equalTo: content.topAnchor, constant: 22),
            grid.bottomAnchor.constraint(equalTo: content.bottomAnchor, constant: -22),
            slider.widthAnchor.constraint(equalToConstant: 220),
            sizeValue.widthAnchor.constraint(equalToConstant: 44),
        ])
        window.contentView = content
    }

    // The window the cat may sit on while it is in front.
    var perchWindow: NSWindow? { window.isVisible && window.isKeyWindow ? window : nil }

    func show() {
        prepare()
        if !window.isVisible { window.center() }
        NSApp.activate(ignoringOtherApps: true)
        window.makeKeyAndOrderFront(nil)
    }

    // Refills every row from the current settings and language.
    func prepare() {
        let language = Settings.language
        window.title = language.settingsText.menuTitle.trimmingCharacters(in: CharacterSet(charactersIn: "…."))
        sizeLabel.stringValue = language.settingsText.size + language.colon.trimmingCharacters(in: .whitespaces)
        poofLabel.stringValue = language.poofText.title + language.colon.trimmingCharacters(in: .whitespaces)
        languageLabel.stringValue = language.menuLabel + language.colon.trimmingCharacters(in: .whitespaces)
        slider.doubleValue = Double(Settings.catSize)
        sizeValue.stringValue = CatSize.percent(Settings.catSize)

        poofPopup.removeAllItems()
        for (mode, title) in zip(PoofMode.allCases, language.poofText.modes) {
            poofPopup.addItem(withTitle: title)
            poofPopup.lastItem?.representedObject = mode.setting
            if mode == Settings.poof { poofPopup.select(poofPopup.lastItem) }
        }
        languagePopup.removeAllItems()
        for choice in Language.all {
            languagePopup.addItem(withTitle: choice.name)
            languagePopup.lastItem?.representedObject = choice.setting
            if choice == language { languagePopup.select(languagePopup.lastItem) }
        }
        login.title = language.loginText.openAtLogin
        if #available(macOS 13.0, *) {
            login.isHidden = false
            login.state = SMAppService.mainApp.status == .enabled ? .on : .off
        } else {
            login.isHidden = true
        }
        updates.title = language.updateText.automatically
        updates.state = Settings.autoCheckUpdates ? .on : .off
        window.layoutIfNeeded()
        window.setContentSize(window.contentView?.fittingSize ?? window.frame.size)
    }

    @objc private func sizeChanged() {
        let size = CatSize.snapped(CGFloat(slider.doubleValue))
        slider.doubleValue = Double(size)
        sizeValue.stringValue = CatSize.percent(size)
        guard size != Settings.catSize else { return }
        Settings.catSize = size
        onSize?()
    }

    @objc private func poofChanged() {
        guard let setting = poofPopup.selectedItem?.representedObject as? String, let mode = PoofMode(setting: setting)
        else { return }
        Settings.poof = mode
        onPoof?()
    }

    @objc private func languageChanged() {
        guard let setting = languagePopup.selectedItem?.representedObject as? String,
              let language = Language(setting: setting) else { return }
        Settings.language = language
        prepare()
        onLanguage?()
    }

    @objc private func loginChanged() {
        onLogin?()
        prepare()
    }

    @objc private func updatesChanged() {
        Settings.autoCheckUpdates = updates.state == .on
    }
}
