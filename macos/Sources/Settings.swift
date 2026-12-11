import CoreGraphics
import Foundation

enum Settings {
    // Built-in values match the Windows build's meltycat-skin.txt; imported skins are "custom:<id>".
    static var skin: SkinChoice {
        get { UserDefaults.standard.string(forKey: "skin").flatMap(SkinChoice.init(setting:)) ?? .builtin(.black) }
        set { UserDefaults.standard.set(newValue.setting, forKey: "skin") }
    }

    static var poof: PoofMode {
        get { UserDefaults.standard.string(forKey: "poof").flatMap(PoofMode.init(setting:)) ?? .quiet }
        set { UserDefaults.standard.set(newValue.setting, forKey: "poof") }
    }

    static var autoCheckUpdates: Bool {
        get { UserDefaults.standard.object(forKey: "autoCheckUpdates") as? Bool ?? true }
        set { UserDefaults.standard.set(newValue, forKey: "autoCheckUpdates") }
    }

    static var lastUpdateCheck: Date? {
        get { UserDefaults.standard.object(forKey: "lastUpdateCheck") as? Date }
        set { UserDefaults.standard.set(newValue, forKey: "lastUpdateCheck") }
    }

    static var encounters: Bool {
        get { UserDefaults.standard.object(forKey: "encounters") as? Bool ?? false }
        set { UserDefaults.standard.set(newValue, forKey: "encounters") }
    }

    // Imported encounters by id. Kept here, never in the encounter file.
    static func encounterEnabled(_ id: String) -> Bool {
        UserDefaults.standard.dictionary(forKey: "encounterEnabled")?[id] as? Bool ?? false
    }

    static func setEncounterEnabled(_ id: String, _ enabled: Bool?) {
        var all = UserDefaults.standard.dictionary(forKey: "encounterEnabled") ?? [:]
        all[id] = enabled
        UserDefaults.standard.set(all, forKey: "encounterEnabled")
    }

    // Music prototype: off unless switched on from the menu, so nothing listens by default.
    static var musicTest: Bool {
        get { UserDefaults.standard.bool(forKey: "musicTest") }
        set { UserDefaults.standard.set(newValue, forKey: "musicTest") }
    }

    // 50%–150% of the usual cat, from the Settings window's slider.
    static var catSize: CGFloat {
        get { CatSize.stored(UserDefaults.standard.object(forKey: "catSize") as? Double) }
        set { UserDefaults.standard.set(Double(newValue), forKey: "catSize") }
    }

    // Follows the system until a language is picked from the menu.
    static var language: Language {
        get { UserDefaults.standard.string(forKey: "language").flatMap(Language.init(setting:)) ?? Language.system() }
        set { UserDefaults.standard.set(newValue.setting, forKey: "language") }
    }
}
