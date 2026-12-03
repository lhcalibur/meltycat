import CoreGraphics
import Foundation

struct EncounterError: Error, CustomStringConvertible {
    let description: String
    init(_ description: String) { self.description = description }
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
        var ease: Ease
    }

    // nil asks nothing: the cat is released.
    struct Cue {
        var at: Double
        var ask: GuestChoreography.Ask?
    }

    static let maxBytes = 64 * 1024
    static let maxSeconds = 30.0
    static let maxEntries = 64
    static let maxShapes = 16
    static let stageLimit: CGFloat = 400
    static let reservedIDs: Set<String> = ["crab"]

    var id: String
    var version: String
    var author: String
    var names: [String: String]
    var descriptions: [String: String]
    var trigger: Trigger
    var asset: Asset?
    var keys: [Key]
    var cues: [Cue]

    var duration: Double { max(keys.last?.at ?? 0, cues.last?.at ?? 0) }

    func name(for language: String) -> String { Self.localized(names, language) }
    func description(for language: String) -> String { Self.localized(descriptions, language) }

    private static func localized(_ texts: [String: String], _ language: String) -> String {
        texts[language] ?? texts["en"] ?? texts.keys.sorted().first.flatMap { texts[$0] } ?? ""
    }

    private static let idPattern = try! NSRegularExpression(pattern: "^[a-z0-9][a-z0-9-]{0,39}$")

    static func parse(_ data: Data) throws -> EncounterSpec {
        guard data.count <= maxBytes else { throw EncounterError("file too large: over \(maxBytes / 1024) KB") }
        guard let root = (try? JSONSerialization.jsonObject(with: data)) as? [String: Any] else {
            throw EncounterError("not a JSON object")
        }
        guard root["format"] as? String == "meltycat-encounter" else { throw EncounterError("not a meltycat-encounter") }
        guard let format = number(root["formatVersion"]), format == format.rounded(), format >= 1 else {
            throw EncounterError("formatVersion")
        }
        guard format == 1 else { throw EncounterError("formatVersion \(Int(format)) needs a newer MeltyCat") }

        guard let id = root["id"] as? String,
              idPattern.firstMatch(in: id, range: NSRange(id.startIndex..., in: id)) != nil else {
            throw EncounterError("id: lowercase letters, digits and dashes, up to 40")
        }
        guard !reservedIDs.contains(id) else { throw EncounterError("id \"\(id)\" is reserved for a built-in encounter") }
        guard let version = root["version"] as? String, (1...32).contains(version.count) else {
            throw EncounterError("version")
        }
        guard let author = root["author"] as? String, (1...64).contains(author.count) else {
            throw EncounterError("author")
        }
        let names = try texts(root["name"], "name", required: true)
        let descriptions = try texts(root["description"], "description", required: false)

        guard let trigger = (root["trigger"] as? [String: Any])?["event"] as? String,
              let event = Trigger(rawValue: trigger) else {
            throw EncounterError("trigger: only {\"event\": \"trash\"} for now")
        }

        let assetList = root["assets"].map { $0 as? [Any] } ?? []
        guard let assetList else { throw EncounterError("assets: must be an array") }
        guard assetList.count <= 1 else { throw EncounterError("assets: only one asset for now") }
        let asset = try assetList.first.map { try parseAsset($0) }

        guard let moves = root["choreography"] as? [String: Any] else { throw EncounterError("choreography") }
        guard moves["style"] as? String == "scripted" else {
            throw EncounterError("choreography.style: only \"scripted\" in this version")
        }
        guard let list = moves["sequence"] as? [Any], (1...maxEntries).contains(list.count) else {
            throw EncounterError("choreography.sequence: 1 to \(maxEntries) entries")
        }
        var keys: [Key] = [], cues: [Cue] = []
        var last = 0.0
        for (index, item) in list.enumerated() {
            let at = "sequence[\(index)]"
            guard let entry = item as? [String: Any] else { throw EncounterError("\(at): must be an object") }
            guard let time = number(entry["at"]), (0...maxSeconds).contains(time) else {
                throw EncounterError("\(at).at: 0 to \(Int(maxSeconds)) seconds")
            }
            guard time >= last else { throw EncounterError("\(at).at: entries must be in time order") }
            last = time
            if let name = entry["asset"] {
                guard let asset, name as? String == asset.id else { throw EncounterError("\(at).asset: unknown asset") }
                func coordinate(_ key: String) throws -> CGFloat {
                    guard let value = number(entry[key]), abs(value) <= Double(stageLimit) else {
                        throw EncounterError("\(at).\(key): -\(Int(stageLimit)) to \(Int(stageLimit))")
                    }
                    return CGFloat(value)
                }
                let opacity = entry["opacity"].map(number) ?? 1
                guard let opacity, (0...1).contains(opacity) else { throw EncounterError("\(at).opacity: 0 to 1") }
                let ease = entry["ease"].map { ($0 as? String).flatMap(Ease.init(rawValue:)) } ?? .linear
                guard let ease else { throw EncounterError("\(at).ease: linear, in, out or inOut") }
                keys.append(Key(at: time, center: CGPoint(x: try coordinate("x"), y: try coordinate("y")),
                                opacity: CGFloat(opacity), ease: ease))
            } else if let action = entry["cat"] {
                cues.append(Cue(at: time, ask: try ask(action as? String, entry["level"], at)))
            } else {
                throw EncounterError("\(at): needs \"asset\" or \"cat\"")
            }
        }
        return EncounterSpec(id: id, version: version, author: author, names: names, descriptions: descriptions,
                             trigger: event, asset: asset, keys: keys, cues: cues)
    }

    private static func ask(_ action: String?, _ level: Any?, _ at: String) throws -> GuestChoreography.Ask? {
        switch action {
        case "doze": return .doze
        case "peek": return .peek
        case "release": return nil
        case "attend":
            guard let level = number(level), [0, 1, 2].contains(level) else {
                throw EncounterError("\(at).level: 0, 1 or 2")
            }
            return .attend(Int(level))
        default: throw EncounterError("\(at).cat: doze, peek, attend or release")
        }
    }

    private static func parseAsset(_ item: Any) throws -> Asset {
        guard let object = item as? [String: Any], let id = object["id"] as? String,
              idPattern.firstMatch(in: id, range: NSRange(id.startIndex..., in: id)) != nil else {
            throw EncounterError("assets[0].id")
        }
        guard let width = number(object["width"]), let height = number(object["height"]),
              (1...200).contains(width), (1...200).contains(height) else {
            throw EncounterError("assets[0].width and height: 1 to 200")
        }
        guard let list = object["shapes"] as? [Any], (1...maxShapes).contains(list.count) else {
            throw EncounterError("assets[0].shapes: 1 to \(maxShapes)")
        }
        let shapes = try list.enumerated().map { index, item -> Shape in
            let at = "assets[0].shapes[\(index)]"
            guard let shape = item as? [String: Any], let text = shape["path"] as? String else {
                throw EncounterError("\(at).path")
            }
            let path: [PathCommand]
            do { path = try SkinSpec.parsePath(text, at: "\(at).path") } catch { throw EncounterError("\(error)") }
            let fill = try shape["fill"].map { try color($0, "\(at).fill") }
            let stroke = try shape["stroke"].map { try color($0, "\(at).stroke") }
            let line = shape["lineWidth"].map(number) ?? 1
            guard let line, (0...20).contains(line) else { throw EncounterError("\(at).lineWidth: 0 to 20") }
            guard fill != nil || stroke != nil else { throw EncounterError("\(at): needs fill or stroke") }
            return Shape(path: path, fill: fill, stroke: stroke, lineWidth: CGFloat(line))
        }
        return Asset(id: id, size: CGSize(width: width, height: height), shapes: shapes)
    }

    private static func texts(_ value: Any?, _ key: String, required: Bool) throws -> [String: String] {
        if value == nil && !required { return [:] }
        if let text = value as? String, (1...400).contains(text.count) { return ["en": text] }
        guard let table = value as? [String: Any], !table.isEmpty, table.count <= 32 else {
            throw EncounterError("\(key): a string, or language codes to strings")
        }
        return try table.mapValues {
            guard let text = $0 as? String, (1...400).contains(text.count) else { throw EncounterError(key) }
            return text
        }
    }

    // "#RRGGBB" or "#RRGGBBAA".
    private static func color(_ value: Any, _ at: String) throws -> Argb {
        let text = value as? String ?? ""
        let hex = text.hasPrefix("#") ? String(text.dropFirst()) : ""
        guard hex.count == 6 || hex.count == 8, let raw = UInt32(hex, radix: 16) else {
            throw EncounterError("\(at): a colour like \"#RRGGBB\"")
        }
        let rgba = hex.count == 6 ? raw << 8 | 0xFF : raw
        return Argb(CGFloat(rgba & 0xFF), CGFloat(rgba >> 24 & 0xFF), CGFloat(rgba >> 16 & 0xFF),
                    CGFloat(rgba >> 8 & 0xFF))
    }

    private static func number(_ value: Any?) -> Double? {
        guard let number = value as? NSNumber, CFGetTypeID(number) != CFBooleanGetTypeID() else { return nil }
        return number.doubleValue.isFinite ? number.doubleValue : nil
    }
}

// Plays one Scripted encounter from its start: elapsed time only, so a held frame clock holds it too.
struct ScriptedPlayer {
    struct Shown: Equatable {
        var center: CGPoint
        var opacity: CGFloat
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
        guard let asset = spec.asset, let left = spec.keys.map(\.center.x).min() else { return 0 }
        return max(0, asset.size.width / 2 - left) + 2
    }

    // How far above the top of the cat's box it must reach, in cat units.
    var rise: CGFloat {
        guard let asset = spec.asset, let top = spec.keys.map(\.center.y).min() else { return 0 }
        return max(0, asset.size.height / 2 - top)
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
            return Shown(center: last.center, opacity: last.opacity)
        }
        let a = spec.keys[next - 1], b = spec.keys[next]
        let p = CGFloat(Self.ease(b.ease, (elapsed - a.at) / (b.at - a.at)))
        return Shown(center: CGPoint(x: a.center.x + (b.center.x - a.center.x) * p,
                                     y: a.center.y + (b.center.y - a.center.y) * p),
                     opacity: a.opacity + (b.opacity - a.opacity) * p)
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

// Imported encounter files, one <id>.json each. A file is only written once it has parsed in full.
struct EncounterLibrary {
    enum Installed: Equatable { case added, updated }

    let directory: URL

    static var standard: EncounterLibrary? {
        FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask).first
            .map { EncounterLibrary(directory: $0.appendingPathComponent("meltycat/encounters", isDirectory: true)) }
    }

    private func file(_ id: String) -> URL { directory.appendingPathComponent("\(id).json") }

    func list() -> [EncounterSpec] {
        let names = (try? FileManager.default.contentsOfDirectory(atPath: directory.path)) ?? []
        return names.filter { $0.hasSuffix(".json") }.sorted().compactMap { name in
            let url = directory.appendingPathComponent(name)
            guard let size = (try? url.resourceValues(forKeys: [.fileSizeKey]))?.fileSize,
                  size <= EncounterSpec.maxBytes, let data = try? Data(contentsOf: url),
                  let spec = try? EncounterSpec.parse(data), name == "\(spec.id).json" else { return nil }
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
        g.translateBy(x: shown.center.x - asset.size.width / 2, y: shown.center.y - asset.size.height / 2)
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
