import CoreGraphics
import Foundation

// Encounters, as defined once for both platforms in encounters/CONTRACT.md.

struct SceneError: Error, CustomStringConvertible {
    let description: String
    init(_ description: String) { self.description = description }
}

// The pure data MeltyCat reads (section 3). v0.3 only loads the built-in Crab Scene.
struct Scene {
    struct Trigger {
        var sources: Set<String>
        var states: Set<String>
        var lingerSeconds: Double
    }

    struct Choreography {
        var farDistance: CGFloat
        var nearDistance: CGFloat
        // Closer than this, the cat notices the guest.
        var noticeDistance: CGFloat
        var waitSeconds: ClosedRange<Double>
        var approachSpeed: CGFloat
        var retreatSpeed: CGFloat
        var reactSeconds: Double
        var settleSeconds: Double
        var resumeSeconds: Double
    }

    var name: String
    var version: String
    var look: String
    var trigger: Trigger
    var choreography: Choreography

    static func parse(_ data: Data) throws -> Scene {
        guard let root = (try? JSONSerialization.jsonObject(with: data)) as? [String: Any] else {
            throw SceneError("not a JSON object")
        }
        guard root["format"] as? String == "meltycat-scene", number(root["formatVersion"]) == 1 else {
            throw SceneError("not a meltycat-scene, format version 1")
        }
        let trigger = root["trigger"] as? [String: Any], signal = trigger?["signal"] as? [String: Any]
        let moves = root["choreography"] as? [String: Any] ?? [:]
        guard moves["kind"] as? String == "approach-retreat" else { throw SceneError("unknown choreography") }
        func value(_ key: String, least: Double = 0) throws -> Double {
            guard let value = number(moves[key]), value >= least else { throw SceneError("choreography.\(key)") }
            return value
        }
        let wait = (moves["waitSeconds"] as? [Any])?.compactMap(number)
        guard let name = root["name"] as? String, let version = root["version"] as? String,
              let look = (root["guest"] as? [String: Any])?["look"] as? String,
              let sources = signal?["sources"] as? [String], let states = signal?["states"] as? [String],
              let linger = number(trigger?["lingerSeconds"]), linger >= 0,
              let wait, wait.count == 2, wait[0] <= wait[1] else {
            throw SceneError("missing or invalid field")
        }
        // The guest may come into the empty left part of the cat's box, up to a footprint deep.
        let far = try value("farDistance"), near = try value("nearDistance", least: -Double(CrabRenderer.footprint.width))
        let notice = moves["noticeDistance"] == nil ? (far + near) / 2 : try value("noticeDistance")
        let choreography = Choreography(
            farDistance: CGFloat(far), nearDistance: CGFloat(near), noticeDistance: CGFloat(notice),
            waitSeconds: wait[0]...wait[1], approachSpeed: CGFloat(try value("approachSpeed")),
            retreatSpeed: CGFloat(try value("retreatSpeed")), reactSeconds: try value("reactSeconds"),
            settleSeconds: try value("settleSeconds"), resumeSeconds: try value("resumeSeconds"))
        guard near < notice, notice <= far, choreography.approachSpeed > 0,
              choreography.retreatSpeed > 0 else {
            throw SceneError("choreography distances or speeds")
        }
        return Scene(name: name, version: version, look: look,
                     trigger: Trigger(sources: Set(sources), states: Set(states), lingerSeconds: linger),
                     choreography: choreography)
    }
}

private func number(_ value: Any?) -> Double? {
    guard let number = value as? NSNumber, CFGetTypeID(number) != CFBooleanGetTypeID() else { return nil }
    return number.doubleValue.isFinite ? number.doubleValue : nil
}

private func integer(_ value: Any?) -> Int? {
    guard let value = number(value), value == value.rounded(), abs(value) < 1e9 else { return nil }
    return Int(value)
}

struct Signal: Equatable {
    var file: String
    var source: String
    var state: String
}

// One bounded pass over the signal directory (section 2.5). Never writes there.
enum SignalReader {
    struct Entry {
        var name: String
        var modified: TimeInterval
        var size: Int
        var contents: () -> Data?
    }

    static let maxEntries = 256, maxReads = 64, maxBytes = 4096

    static var directory: URL? {
        FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask).first?
            .appendingPathComponent("meltycat/signals", isDirectory: true)
    }

    private static let namePattern = try! NSRegularExpression(pattern: "^([a-z0-9-]{1,32})\\.([A-Za-z0-9_-]{1,64})\\.json$")
    private static let idPattern = try! NSRegularExpression(pattern: "^[A-Za-z0-9_-]{1,64}$")
    private static let timePattern = try! NSRegularExpression(
        pattern: "^\\d{4}-\\d\\d-\\d\\dT\\d\\d:\\d\\d:\\d\\d(\\.\\d+)?Z$")
    private static let wholeSeconds: ISO8601DateFormatter = {
        let formatter = ISO8601DateFormatter()
        formatter.formatOptions = [.withInternetDateTime]
        return formatter
    }()
    private static let fractionalSeconds: ISO8601DateFormatter = {
        let formatter = ISO8601DateFormatter()
        formatter.formatOptions = [.withInternetDateTime, .withFractionalSeconds]
        return formatter
    }()

    private static func matches(_ pattern: NSRegularExpression, _ text: String) -> [String]? {
        let range = NSRange(text.startIndex..., in: text)
        guard let match = pattern.firstMatch(in: text, range: range) else { return nil }
        return (0..<match.numberOfRanges).map { i in
            Range(match.range(at: i), in: text).map { String(text[$0]) } ?? ""
        }
    }

    static func pass(_ entries: [Entry], now: TimeInterval) -> [Signal] {
        let candidates = entries.prefix(maxEntries)
            .filter { matches(namePattern, $0.name) != nil }
            .sorted { $0.modified != $1.modified ? $0.modified > $1.modified : $0.name < $1.name }
            .prefix(maxReads)
        return candidates.compactMap { entry -> Signal? in
            guard entry.size <= maxBytes, let data = entry.contents(), data.count <= maxBytes else { return nil }
            return signal(entry.name, data, now: now)
        }.sorted { $0.file < $1.file }
    }

    static func pass(directory: URL, now: TimeInterval) -> [Signal] {
        let keys: [URLResourceKey] = [.contentModificationDateKey, .fileSizeKey]
        guard let walk = FileManager.default.enumerator(at: directory, includingPropertiesForKeys: keys,
                                                        options: [.skipsSubdirectoryDescendants]) else { return [] }
        var entries: [Entry] = []
        while entries.count < maxEntries, let url = walk.nextObject() as? URL {
            let values = try? url.resourceValues(forKeys: Set(keys))
            entries.append(Entry(name: url.lastPathComponent,
                                 modified: values?.contentModificationDate?.timeIntervalSince1970 ?? 0,
                                 size: values?.fileSize ?? Int.max) {
                guard let handle = try? FileHandle(forReadingFrom: url) else { return nil }
                defer { try? handle.close() }
                return try? handle.read(upToCount: maxBytes + 1)
            })
        }
        return pass(entries, now: now)
    }

    static func signal(_ name: String, _ data: Data, now: TimeInterval) -> Signal? {
        guard let parts = matches(namePattern, name),
              let json = (try? JSONSerialization.jsonObject(with: data)) as? [String: Any],
              json["protocol"] as? String == "meltycat-signal", integer(json["protocolVersion"]) == 1,
              json["source"] as? String == parts[1], json["instance"] as? String == parts[2],
              let state = json["state"] as? String, state == "working" || state == "waiting",
              let stamp = json["updatedAt"] as? String, matches(timePattern, stamp) != nil,
              let updated = (wholeSeconds.date(from: stamp) ?? fractionalSeconds.date(from: stamp))?
                  .timeIntervalSince1970,
              let ttl = integer(json["ttlSeconds"]), (10...86400).contains(ttl) else { return nil }
        if let turn = json["turn"], !((turn as? String).map { matches(idPattern, $0) != nil } ?? false) { return nil }
        guard updated <= now + 60, now <= updated + Double(ttl) else { return nil }
        return Signal(file: name, source: parts[1], state: state)
    }
}

// Turns the valid signals into the guest's presence (section 3.2).
struct EncounterTrigger {
    enum Presence: String { case absent, present, lingering }

    let trigger: Scene.Trigger
    private(set) var presence = Presence.absent
    private var lingerFrom: TimeInterval?

    init(_ trigger: Scene.Trigger) { self.trigger = trigger }

    mutating func update(_ signals: [Signal], now: TimeInterval) -> Presence {
        if signals.contains(where: { trigger.sources.contains($0.source) && trigger.states.contains($0.state) }) {
            presence = .present
            lingerFrom = nil
        } else if presence != .absent && lingerFrom == nil {
            presence = .lingering
            lingerFrom = now
        }
        if presence == .lingering, let lingerFrom, now - lingerFrom >= trigger.lingerSeconds {
            presence = .absent
            self.lingerFrom = nil
        }
        return presence
    }
}

// The approach-retreat loop (section 5). Distances are cat units left of the cat's box.
struct GuestChoreography {
    enum Phase { case hidden, entering, waiting, approaching, near, retreating, settling, leaving }

    struct Frame: Equatable {
        var visible: Bool
        var distance: CGFloat
        var attend: Int?
    }

    // How far beyond the far point the guest walks in from and out to, and how much faster than its approach.
    static let offstage: CGFloat = 40
    static let strollFactor: CGFloat = 2

    let choreography: Scene.Choreography
    private var random: AnyGenerator
    private(set) var phase = Phase.hidden
    private var distance: CGFloat = 0
    private var timer: Double = 0
    private var resumeLeft: Double = 0
    private var braceHeld: Double = 0
    private var attending = false

    init(_ choreography: Scene.Choreography, random: any RandomNumberGenerator = SystemRandomNumberGenerator()) {
        self.choreography = choreography
        self.random = AnyGenerator(base: random)
    }

    private mutating func drawWait() -> Double { Double.random(in: choreography.waitSeconds, using: &random) }

    mutating func advance(dt: Double, presence: EncounterTrigger.Presence, attentionOnGuest: Bool,
                          bracedAtGuest: Bool, room: CGFloat?, reduceMotion: Bool) -> Frame {
        let c = choreography
        let wanted = presence != .absent
        let far = min(c.farDistance, room ?? 0)
        let fits = room.map { $0 >= c.nearDistance } ?? false
        let outside = min(far + Self.offstage, room ?? 0)

        if !wanted {
            if phase != .hidden && phase != .leaving { phase = reduceMotion ? .hidden : .leaving }
        } else if phase == .hidden || phase == .leaving {
            if phase == .hidden { distance = outside }
            phase = .entering
        }
        if reduceMotion {
            if phase == .leaving { phase = .hidden }
            if phase != .hidden {
                phase = .waiting
                distance = far
            }
        }
        guard phase != .hidden else { return Frame(visible: false, distance: distance, attend: nil) }
        // Without room the guest is hidden and everything waits.
        guard fits else { return Frame(visible: false, distance: distance, attend: nil) }
        if reduceMotion { return Frame(visible: true, distance: far, attend: nil) }

        // Only a cat taken away waits resumeSeconds before the guest moves on; a cat just noticing it doesn't.
        if attending && !attentionOnGuest {
            resumeLeft = c.resumeSeconds
        } else if attentionOnGuest {
            resumeLeft = max(0, resumeLeft - dt)
        }
        attending = attentionOnGuest
        let ready = attentionOnGuest && resumeLeft == 0
        let step = CGFloat(dt)
        switch phase {
        case .hidden:
            break
        case .entering:
            // A guest called back while leaving may be nearer than the far point.
            let move = c.approachSpeed * Self.strollFactor * step
            distance = distance > far ? max(far, distance - move) : min(far, distance + move)
            if distance == far {
                phase = .waiting
                timer = drawWait()
            }
        case .waiting:
            distance = min(distance, far)
            timer -= dt
            if timer <= 0 { phase = .approaching }
        case .approaching:
            // Unnoticed, the guest creeps closer whatever the cat is doing.
            if distance > c.noticeDistance || ready {
                distance = max(c.nearDistance, distance - c.approachSpeed * step)
            }
            if distance <= c.nearDistance {
                phase = .near
                braceHeld = 0
            }
        case .near:
            braceHeld = ready && bracedAtGuest ? braceHeld + dt : 0
            if braceHeld >= c.reactSeconds - 1e-9 { phase = .retreating }
        case .retreating:
            distance = min(far, distance + c.retreatSpeed * step)
            if distance >= far {
                phase = .settling
                timer = c.settleSeconds
            }
        case .settling:
            timer -= dt
            if timer <= 0 {
                phase = .waiting
                timer = drawWait()
            }
        case .leaving:
            distance = min(outside, distance + c.approachSpeed * Self.strollFactor * step)
            if distance >= outside { phase = .hidden }
        }

        // The cat lives its own life until the guest creeps past noticeDistance, and watches it run back home.
        switch phase {
        case .hidden: return Frame(visible: false, distance: distance, attend: nil)
        case .approaching:
            return Frame(visible: true, distance: distance, attend: distance <= c.noticeDistance ? 1 : nil)
        case .near: return Frame(visible: true, distance: distance, attend: ready ? 2 : 1)
        case .retreating: return Frame(visible: true, distance: distance, attend: 2)
        default: return Frame(visible: true, distance: distance, attend: nil)
        }
    }
}

// One Scene driven from the signal directory, owned by the app while Encounters is enabled.
struct EncounterRuntime {
    struct Guest: Equatable {
        var distance: CGFloat
        var walk: CGFloat
        var blink: CGFloat
        var alpha: CGFloat
        // How far left of the cat's box the overlay must reach, in cat units.
        var extent: CGFloat
        // Where the cat looks, in cat-local coordinates.
        var target: CGPoint {
            CGPoint(x: -distance - CrabRenderer.footprint.width / 2,
                    y: CGFloat(CatGeometry.cornerY) - CrabRenderer.footprint.height / 2)
        }
    }

    static let pollInterval: TimeInterval = 2

    let scene: Scene
    private var trigger: EncounterTrigger
    private var loop: GuestChoreography
    private var signals: [Signal] = []
    private var nextPoll = -TimeInterval.infinity
    private var lastTime: TimeInterval?
    private var lastDistance: CGFloat?
    private var walk: CGFloat = 0
    private var blinkClock: Double = 0
    private var nextBlink = Double.random(in: 2.5...6)
    private static let blinkDuration = 0.18

    init(scene: Scene) {
        self.scene = scene
        trigger = EncounterTrigger(scene.trigger)
        loop = GuestChoreography(scene.choreography)
    }

    static func load() -> EncounterRuntime? {
        guard let url = Bundle.main.resourceURL?.appendingPathComponent("encounters/crab.scene.json"),
              let data = try? Data(contentsOf: url), let scene = try? Scene.parse(data) else { return nil }
        return EncounterRuntime(scene: scene)
    }

    // After the screens wake, read the signals before anything else moves.
    mutating func pollSoon() { nextPoll = -.infinity }

    // `now` is the frame clock; signal times are wall-clock seconds since 1970.
    mutating func advance(now: TimeInterval, wallClock: TimeInterval, attentionOnGuest: Bool, bracedAtGuest: Bool,
                          room: CGFloat?, reduceMotion: Bool) -> (guest: Guest?, attend: Int?) {
        if now >= nextPoll {
            signals = SignalReader.directory.map { SignalReader.pass(directory: $0, now: wallClock) } ?? []
            nextPoll = now + Self.pollInterval
        }
        let presence = trigger.update(signals, now: wallClock)
        // Long gaps (a stalled frame, a sleeping display) never fast-forward the choreography.
        let dt = min(max(now - (lastTime ?? now), 0), 0.1)
        lastTime = now
        let frame = loop.advance(dt: dt, presence: presence, attentionOnGuest: attentionOnGuest,
                                 bracedAtGuest: bracedAtGuest, room: room, reduceMotion: reduceMotion)
        guard frame.visible, let room else {
            lastDistance = nil
            return (nil, nil)
        }
        if let lastDistance { walk += abs(frame.distance - lastDistance) * 0.9 }
        blinkClock += dt
        if blinkClock >= nextBlink + Self.blinkDuration { nextBlink = blinkClock + Double.random(in: 2.5...6) }
        let blinkPhase = (blinkClock - nextBlink) / Self.blinkDuration
        let blink = blinkPhase > 0 && blinkPhase < 1 ? CGFloat(sin(.pi * blinkPhase)) : 0
        lastDistance = frame.distance
        let far = min(scene.choreography.farDistance, room)
        let alpha = min(max(1 - (frame.distance - far) / GuestChoreography.offstage, 0), 1)
        let extent = min(room, far + GuestChoreography.offstage) + CrabRenderer.footprint.width + 2
        return (Guest(distance: frame.distance, walk: walk, blink: blink, alpha: alpha, extent: extent), frame.attend)
    }
}
