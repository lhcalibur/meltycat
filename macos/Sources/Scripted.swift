import CoreGraphics
import Foundation

// Every refusal starts with the path of the field that failed, then ": " (encounters/CONTRACT.md 3.7).
struct EncounterError: Error, CustomStringConvertible {
    let description: String
    init(_ path: String, _ reason: String) { description = path.isEmpty ? reason : "\(path): \(reason)" }
}

// What every Encounter file starts with: format, identity and the text people see (CONTRACT.md 3.1).
struct EncounterMetadata {
    static let maxBytes = 64 * 1024
    static let builtInIDs: Set<String> = ["crab", "paper-ball"]
    static let languages: Set<String> = ["en", "zh-CN", "zh-TW", "ja", "ko", "es", "fr", "ru", "th", "vi", "de", "id",
                                         "pt", "tr", "it"]

    var id: String
    var version: String
    var author: String
    var names: [String: String]
    var descriptions: [String: String]

    func name(for language: String) -> String { Self.localized(names, language) }
    func description(for language: String) -> String { Self.localized(descriptions, language) }

    private static func localized(_ texts: [String: String], _ language: String) -> String {
        texts[language] ?? texts["en"] ?? texts.keys.sorted().first.flatMap { texts[$0] } ?? ""
    }

    static let idPattern = try! NSRegularExpression(pattern: "^[a-z0-9][a-z0-9-]{0,39}$")

    static func isID(_ value: Any?) -> Bool {
        guard let id = value as? String else { return false }
        return idPattern.firstMatch(in: id, range: NSRange(id.startIndex..., in: id)) != nil
    }

    // The JSON object of a meltycat-encounter file this version can read.
    static func root(_ data: Data) throws -> [String: Any] {
        guard data.count <= maxBytes else { throw EncounterError("", "file too large: over \(maxBytes / 1024) KB") }
        guard let root = (try? JSONSerialization.jsonObject(with: data)) as? [String: Any] else {
            throw EncounterError("", "not a JSON object")
        }
        guard root["format"] as? String == "meltycat-encounter" else {
            throw EncounterError("format", "expected \"meltycat-encounter\"")
        }
        guard let format = number(root["formatVersion"]), format == format.rounded(), format >= 1 else {
            throw EncounterError("formatVersion", "a whole number")
        }
        guard format == 1 else { throw EncounterError("formatVersion", "\(Int(format)) needs a newer MeltyCat") }
        return root
    }

    static func parse(_ root: [String: Any], builtIn: Bool) throws -> EncounterMetadata {
        guard isID(root["id"]), let id = root["id"] as? String else {
            throw EncounterError("id", "lowercase letters, digits and dashes, up to 40")
        }
        guard builtIn || !builtInIDs.contains(id) else {
            throw EncounterError("id", "\"\(id)\" belongs to a built-in encounter")
        }
        guard let version = root["version"] as? String, (1...32).contains(version.count) else {
            throw EncounterError("version", "1 to 32 characters")
        }
        guard let author = root["author"] as? String, (1...64).contains(author.count) else {
            throw EncounterError("author", "1 to 64 characters")
        }
        for (key, limit) in [("homepage", 200), ("license", 64)] where root[key] != nil {
            guard let text = root[key] as? String, text.count <= limit else {
                throw EncounterError(key, "a string up to \(limit) characters")
            }
        }
        return EncounterMetadata(id: id, version: version, author: author,
                                 names: try texts(root["name"], "name", limit: 40)!,
                                 descriptions: try texts(root["description"], "description", limit: 400) ?? [:])
    }

    // A string counts as English; an object maps language codes to strings, unknown codes ignored.
    private static func texts(_ value: Any?, _ key: String, limit: Int) throws -> [String: String]? {
        guard let value else {
            if key == "name" { throw EncounterError(key, "required") }
            return nil
        }
        let reason = "1 to \(limit) characters, or language codes to such strings"
        if let text = value as? String {
            guard (1...limit).contains(text.count) else { throw EncounterError(key, reason) }
            return ["en": text]
        }
        guard let table = value as? [String: Any], table.count <= 32 else { throw EncounterError(key, reason) }
        var texts: [String: String] = [:]
        for (language, text) in table where languages.contains(language) {
            guard let text = text as? String, (1...limit).contains(text.count) else {
                throw EncounterError("\(key).\(language)", reason)
            }
            texts[language] = text
        }
        guard !texts.isEmpty else { throw EncounterError(key, "needs at least one known language") }
        return texts
    }

    static func number(_ value: Any?) -> Double? {
        guard let number = value as? NSNumber, CFGetTypeID(number) != CFBooleanGetTypeID() else { return nil }
        return number.doubleValue.isFinite ? number.doubleValue : nil
    }
}

// A meltycat-encounter file whose choreography is Scripted: one optional asset moved through keys on a single track,
// and cues that ask the cat for one of its existing actions. Pure data; nothing in it runs.
struct EncounterSpec {
    enum Trigger: String { case trash }
    enum Ease: String { case linear, `in`, out, inOut }

    struct Shape {
        var path: [PathCommand]
        var fill: Argb?
        var stroke: Argb?
        var lineWidth: CGFloat
    }

    struct Asset {
        var id: String
        var size: CGSize
        var shapes: [Shape]
    }

    // Where the asset's centre is at a moment, in cat units from the top left of the cat's box.
    struct Key {
        var at: Double
        var center: CGPoint
        var opacity: CGFloat
        var rotation: CGFloat
        var ease: Ease
    }

    // nil asks nothing: the cat is released.
    struct Cue {
        var at: Double
        var ask: GuestChoreography.Ask?
    }

    static let maxSeconds = 30.0
    static let maxDegrees = 3600.0
    static let maxEntries = 64
    static let maxShapes = 16
    static let stageLimit: CGFloat = 400

    var metadata: EncounterMetadata
    var trigger: Trigger
    var asset: Asset?
    var keys: [Key]
    var cues: [Cue]

    var id: String { metadata.id }
    var version: String { metadata.version }
    var author: String { metadata.author }
    var names: [String: String] { metadata.names }
    var descriptions: [String: String] { metadata.descriptions }
    var duration: Double { max(keys.last?.at ?? 0, cues.last?.at ?? 0) }

    func name(for language: String) -> String { metadata.name(for: language) }
    func description(for language: String) -> String { metadata.description(for: language) }

    // builtIn allows a built-in id; everything else is checked the same for built-in and imported files.
    static func parse(_ data: Data, builtIn: Bool = false) throws -> EncounterSpec {
        let root = try EncounterMetadata.root(data)
        let metadata = try EncounterMetadata.parse(root, builtIn: builtIn)

        guard let trigger = root["trigger"] as? [String: Any] else { throw EncounterError("trigger", "required") }
        guard let name = trigger["event"] else {
            if trigger["signal"] != nil || trigger["idle"] != nil {
                throw EncounterError("trigger", "a signal or idle trigger is only for built-in Back & Forth encounters")
            }
            throw EncounterError("trigger", "needs an event")
        }
        guard let event = name as? String else { throw EncounterError("trigger.event", "a string") }
        guard let trash = Trigger(rawValue: event) else {
            throw EncounterError("trigger.event", "\"\(event)\" needs a newer MeltyCat")
        }

        guard let moves = root["choreography"] as? [String: Any] else {
            throw EncounterError("choreography", "required")
        }
        switch moves["style"] as? String {
        case "scripted": break
        case "wait-and-go": throw EncounterError("choreography.style", "\"wait-and-go\" needs a newer MeltyCat")
        case "back-and-forth":
            throw EncounterError("choreography.style", "\"back-and-forth\" is only for built-in encounters")
        default: throw EncounterError("choreography.style", "\"scripted\"")
        }

        let assetList = root["assets"].map { $0 as? [Any] } ?? []
        guard let assetList else { throw EncounterError("assets", "an array") }
        guard assetList.count <= 1 else { throw EncounterError("assets", "one asset at most in this version") }
        let asset = try assetList.first.map { try parseAsset($0) }

        guard let list = moves["sequence"] as? [Any], (1...maxEntries).contains(list.count) else {
            throw EncounterError("choreography.sequence", "1 to \(maxEntries) entries")
        }
        var keys: [Key] = [], cues: [Cue] = []
        var last = 0.0
        for (index, item) in list.enumerated() {
            let at = "choreography.sequence[\(index)]"
            guard let entry = item as? [String: Any] else { throw EncounterError(at, "an object") }
            guard let time = number(entry["at"]), (0...maxSeconds).contains(time) else {
                throw EncounterError("\(at).at", "0 to \(Int(maxSeconds)) seconds")
            }
            guard time >= last else { throw EncounterError("\(at).at", "entries must be in time order") }
            last = time
            if let name = entry["asset"] {
                guard let asset, name as? String == asset.id else { throw EncounterError("\(at).asset", "unknown asset") }
                func coordinate(_ key: String) throws -> CGFloat {
                    guard let value = number(entry[key]), abs(value) <= Double(stageLimit) else {
                        throw EncounterError("\(at).\(key)", "-\(Int(stageLimit)) to \(Int(stageLimit))")
                    }
                    return CGFloat(value)
                }
                let center = CGPoint(x: try coordinate("x"), y: try coordinate("y"))
                let opacity = entry["opacity"].map(number) ?? 1
                guard let opacity, (0...1).contains(opacity) else { throw EncounterError("\(at).opacity", "0 to 1") }
                let rotation = entry["rotation"].map(number) ?? 0
                guard let rotation, abs(rotation) <= maxDegrees else {
                    throw EncounterError("\(at).rotation", "-\(Int(maxDegrees)) to \(Int(maxDegrees)) degrees")
                }
                let ease = entry["ease"].map { ($0 as? String).flatMap(Ease.init(rawValue:)) } ?? .linear
                guard let ease else { throw EncounterError("\(at).ease", "linear, in, out or inOut") }
                keys.append(Key(at: time, center: center, opacity: CGFloat(opacity), rotation: CGFloat(rotation),
                                ease: ease))
            } else if let action = entry["cat"] {
                cues.append(Cue(at: time, ask: try ask(action as? String, entry["level"], at)))
            } else {
                throw EncounterError(at, "needs \"asset\" or \"cat\"")
            }
        }
        return EncounterSpec(metadata: metadata, trigger: trash, asset: asset, keys: keys, cues: cues)
    }

    private static func ask(_ action: String?, _ level: Any?, _ at: String) throws -> GuestChoreography.Ask? {
        switch action {
        case "doze": return .doze
        case "peek": return .peek
        case "release": return nil
        case "attend":
            guard let level = number(level), [0, 1, 2].contains(level) else {
                throw EncounterError("\(at).level", "0, 1 or 2")
            }
            return .attend(Int(level))
        default: throw EncounterError("\(at).cat", "doze, peek, attend or release")
        }
    }

    private static func parseAsset(_ item: Any) throws -> Asset {
        let at = "assets[0]"
        guard let object = item as? [String: Any] else { throw EncounterError(at, "an object") }
        guard EncounterMetadata.isID(object["id"]), let id = object["id"] as? String else {
            throw EncounterError("\(at).id", "lowercase letters, digits and dashes, up to 40")
        }
        if object["look"] != nil {
            throw EncounterError("\(at).look", "native looks are only for built-in Back & Forth encounters")
        }
        func side(_ key: String) throws -> CGFloat {
            guard let value = number(object[key]), (1...200).contains(value) else {
                throw EncounterError("\(at).\(key)", "1 to 200")
            }
            return CGFloat(value)
        }
        let size = CGSize(width: try side("width"), height: try side("height"))
        guard let list = object["shapes"] as? [Any], (1...maxShapes).contains(list.count) else {
            throw EncounterError("\(at).shapes", "1 to \(maxShapes)")
        }
        let shapes = try list.enumerated().map { index, item -> Shape in
            let at = "\(at).shapes[\(index)]"
            guard let shape = item as? [String: Any] else { throw EncounterError(at, "an object") }
            guard let text = shape["path"] as? String else { throw EncounterError("\(at).path", "required") }
            let path: [PathCommand]
            do { path = try SkinSpec.parsePath(text, at: "\(at).path") } catch {
                let message = "\(error)"
                throw EncounterError("", message.hasPrefix("\(at).path") ? message : "\(at).path: \(message)")
            }
            let fill = try shape["fill"].map { try color($0, "\(at).fill") }
            let stroke = try shape["stroke"].map { try color($0, "\(at).stroke") }
            let line = shape["lineWidth"].map(number) ?? 1
            guard let line, (0...20).contains(line) else { throw EncounterError("\(at).lineWidth", "0 to 20") }
            guard fill != nil || stroke != nil else { throw EncounterError(at, "needs a fill or a stroke") }
            return Shape(path: path, fill: fill, stroke: stroke, lineWidth: CGFloat(line))
        }
        return Asset(id: id, size: size, shapes: shapes)
    }

    // "#RRGGBB" or "#RRGGBBAA".
    private static func color(_ value: Any, _ at: String) throws -> Argb {
        let text = value as? String ?? ""
        let hex = text.hasPrefix("#") ? String(text.dropFirst()) : ""
        guard hex.count == 6 || hex.count == 8, let raw = UInt32(hex, radix: 16) else {
            throw EncounterError(at, "a colour like \"#RRGGBB\"")
        }
        let rgba = hex.count == 6 ? raw << 8 | 0xFF : raw
        return Argb(CGFloat(rgba & 0xFF), CGFloat(rgba >> 24 & 0xFF), CGFloat(rgba >> 16 & 0xFF),
                    CGFloat(rgba >> 8 & 0xFF))
    }

    private static func number(_ value: Any?) -> Double? { EncounterMetadata.number(value) }
}

// Plays one Scripted encounter from its start: elapsed time only, so a held frame clock holds it too.
struct ScriptedPlayer {
    struct Shown: Equatable {
        var center: CGPoint
        var opacity: CGFloat
        // Degrees, clockwise on screen, about the asset's centre.
        var rotation: CGFloat = 0
    }

    struct Frame: Equatable {
        var asset: Shown?
        var ask: GuestChoreography.Ask?
    }

    let spec: EncounterSpec
    private(set) var elapsed: Double = 0

    init(_ spec: EncounterSpec) { self.spec = spec }

    var finished: Bool { elapsed >= spec.duration }

    // How far left of the cat's box the overlay must reach, in cat units.
    var extent: CGFloat {
        guard let left = spec.keys.map(\.center.x).min() else { return 0 }
        return max(0, reach.width - left) + 2
    }

    // How far above the top of the cat's box it must reach, in cat units.
    var rise: CGFloat {
        guard let top = spec.keys.map(\.center.y).min() else { return 0 }
        return max(0, reach.height - top)
    }

    // Half the asset's size, or half its diagonal every way once it turns.
    private var reach: CGSize {
        guard let size = spec.asset?.size else { return .zero }
        guard spec.keys.contains(where: { $0.rotation != 0 }) else {
            return CGSize(width: size.width / 2, height: size.height / 2)
        }
        let half = hypot(size.width, size.height) / 2
        return CGSize(width: half, height: half)
    }

    mutating func advance(dt: Double) -> Frame {
        elapsed += max(0, dt)
        let ask = spec.cues.last { $0.at <= elapsed }?.ask
        return Frame(asset: sample(), ask: ask)
    }

    private func sample() -> Shown? {
        guard spec.asset != nil, let first = spec.keys.first, elapsed >= first.at else { return nil }
        guard let next = spec.keys.firstIndex(where: { $0.at > elapsed }) else {
            let last = spec.keys[spec.keys.count - 1]
            return Shown(center: last.center, opacity: last.opacity, rotation: last.rotation)
        }
        let a = spec.keys[next - 1], b = spec.keys[next]
        let p = CGFloat(Self.ease(b.ease, (elapsed - a.at) / (b.at - a.at)))
        return Shown(center: CGPoint(x: a.center.x + (b.center.x - a.center.x) * p,
                                     y: a.center.y + (b.center.y - a.center.y) * p),
                     opacity: a.opacity + (b.opacity - a.opacity) * p,
                     rotation: a.rotation + (b.rotation - a.rotation) * p)
    }

    private static func ease(_ ease: EncounterSpec.Ease, _ t: Double) -> Double {
        switch ease {
        case .linear: t
        case .in: t * t
        case .out: 1 - (1 - t) * (1 - t)
        case .inOut: t < 0.5 ? 2 * t * t : 1 - 2 * (1 - t) * (1 - t)
        }
    }
}

// Imported encounter files, one <id>.meltyencounter each (CONTRACT.md 6.1). A file is only written once it has parsed
// in full; anything else in the folder is skipped and left alone.
struct EncounterLibrary {
    enum Installed: Equatable { case added, updated }

    static let fileExtension = "meltyencounter"

    let directory: URL

    static var standard: EncounterLibrary? {
        FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask).first
            .map { EncounterLibrary(directory: $0.appendingPathComponent("meltycat/encounters", isDirectory: true)) }
    }

    private func file(_ id: String) -> URL { directory.appendingPathComponent("\(id).\(Self.fileExtension)") }

    func list() -> [EncounterSpec] {
        let names = (try? FileManager.default.contentsOfDirectory(atPath: directory.path)) ?? []
        return names.filter { $0.hasSuffix(".\(Self.fileExtension)") }.sorted().compactMap { name in
            let url = directory.appendingPathComponent(name)
            guard let size = (try? url.resourceValues(forKeys: [.fileSizeKey]))?.fileSize,
                  size <= EncounterMetadata.maxBytes, let data = try? Data(contentsOf: url),
                  let spec = try? EncounterSpec.parse(data), name == "\(spec.id).\(Self.fileExtension)" else { return nil }
            return spec
        }
    }

    // The id an import of this file would update, if it is already installed.
    func existing(_ data: Data) -> String? {
        guard let spec = try? EncounterSpec.parse(data),
              FileManager.default.fileExists(atPath: file(spec.id).path) else { return nil }
        return spec.id
    }

    @discardableResult
    func install(_ data: Data) throws -> Installed {
        let spec = try EncounterSpec.parse(data)
        let target = file(spec.id)
        let replacing = FileManager.default.fileExists(atPath: target.path)
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
        try data.write(to: target, options: .atomic)
        return replacing ? .updated : .added
    }

    func remove(_ id: String) {
        try? FileManager.default.removeItem(at: file(id))
    }
}

// The Encounters that come with the app, read from its own bundle (CONTRACT.md 6.1).
enum BuiltInEncounters {
    private static func data(_ id: String) -> Data? {
        Bundle.main.resourceURL.flatMap {
            try? Data(contentsOf: $0.appendingPathComponent("encounters/\(id).\(EncounterLibrary.fileExtension)"))
        }
    }

    static let crab: EncounterMetadata? = data("crab").flatMap { try? SneakSpec.parse($0).metadata }
    static let paperBall: EncounterSpec? = data("paper-ball").flatMap { try? EncounterSpec.parse($0, builtIn: true) }

    // Built-in Scripted Encounters, in the order they come before imported ones (CONTRACT.md 5.5).
    static var scripted: [EncounterSpec] { [paperBall].compactMap { $0 } }
}

// Items in the Trash, counted from the folder's own link count. Only a rise means something was thrown away; the
// first count, an emptied Trash or a restored file only move the baseline.
struct TrashCount {
    private var last: Int?

    mutating func update(_ count: Int?) -> Bool {
        guard let count else { return false }
        defer { last = count }
        return last.map { count > $0 } ?? false
    }
}

// What the overlay shows of a playing Scripted encounter.
struct ScriptedShow: Equatable {
    var id: String
    var shown: ScriptedPlayer.Shown?
    var extent: CGFloat
    var rise: CGFloat
}

enum ScriptedRenderer {
    // Draws in cat units, with the cat's box at the origin.
    static func draw(_ asset: EncounterSpec.Asset, _ shown: ScriptedPlayer.Shown, in g: CGContext) {
        guard shown.opacity > 0 else { return }
        g.saveGState()
        g.setAlpha(shown.opacity)
        g.beginTransparencyLayer(auxiliaryInfo: nil)
        g.translateBy(x: shown.center.x, y: shown.center.y)
        g.rotate(by: shown.rotation * .pi / 180)
        g.translateBy(x: -asset.size.width / 2, y: -asset.size.height / 2)
        for shape in asset.shapes {
            let path = CGMutablePath()
            for command in shape.path {
                switch command {
                case .move(let p): path.move(to: p)
                case .line(let p): path.addLine(to: p)
                case .quad(let c, let p): path.addQuadCurve(to: p, control: c)
                case .cubic(let c1, let c2, let p): path.addCurve(to: p, control1: c1, control2: c2)
                case .close: path.closeSubpath()
                }
            }
            if let fill = shape.fill {
                g.addPath(path)
                g.setFillColor(fill.cg)
                g.fillPath()
            }
            if let stroke = shape.stroke, shape.lineWidth > 0 {
                g.addPath(path)
                g.setStrokeColor(stroke.cg)
                g.setLineWidth(shape.lineWidth)
                g.setLineJoin(.round)
                g.setLineCap(.round)
                g.strokePath()
            }
        }
        g.endTransparencyLayer()
        g.restoreGState()
    }
}
