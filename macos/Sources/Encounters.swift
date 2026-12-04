import CoreGraphics
import Foundation

// Encounters, as defined once for both platforms in encounters/CONTRACT.md.

// The crab's Encounter file: a state trigger and Back & Forth with pattern sneak, for built-in files only
// (section 3.5 and crab/CONTRACT.md).
struct SneakSpec {
    struct Trigger {
        var sources: Set<String>
        var states: Set<String>
        var lingerSeconds: Double
        var idle: Idle? = nil
    }

    // A guest that may come while the cat sleeps by real idle: a roll after asleepSeconds, once per sleep.
    struct Idle: Equatable {
        var asleepSeconds: Double
        var chance: Double
        var rounds: ClosedRange<Int>
        var cooldownSeconds: ClosedRange<Double>

        static func parse(_ rule: [String: Any]) throws -> Idle {
            let rounds = (rule["rounds"] as? [Any])?.compactMap(integer)
            let cooldown = (rule["cooldownSeconds"] as? [Any])?.compactMap(number)
            guard let asleep = number(rule["asleepSeconds"]), asleep >= 0,
                  let chance = number(rule["chance"]), (0...1).contains(chance),
                  let rounds, rounds.count == 2, 1 <= rounds[0], rounds[0] <= rounds[1],
                  let cooldown, cooldown.count == 2, 0 <= cooldown[0], cooldown[0] <= cooldown[1] else {
                throw EncounterError("trigger.idle", "asleepSeconds, chance, rounds and cooldownSeconds")
            }
            return Idle(asleepSeconds: asleep, chance: chance, rounds: rounds[0]...rounds[1],
                        cooldownSeconds: cooldown[0]...cooldown[1])
        }
    }

    struct Choreography {
        var farDistance: CGFloat
        var nearDistance: CGFloat
        var waitSeconds: ClosedRange<Double>
        var approachSpeed: CGFloat
        var retreatSpeed: CGFloat
        var reactSeconds: Double
        var settleSeconds: Double
        var resumeSeconds: Double
        // How the guest creeps: steps and hesitations, and how often and how long the dozing cat peeks.
        var stepSeconds: ClosedRange<Double> = 0.5...1.2
        var pauseSeconds: ClosedRange<Double> = 0.3...1.0
        var peekEverySeconds: ClosedRange<Double> = 3...8
        var peekSeconds: ClosedRange<Double> = 1...2
        // Beside the cat, how long it stares at level 1 before it springs up.
        var stareSeconds: Double = 0
        // Now and then a bold dash instead of a careful step.
        var dashChance: Double = 0
        var dashSpeed: CGFloat = 36
        var dashSeconds: ClosedRange<Double> = 0.4...0.8
    }

    var metadata: EncounterMetadata
    var look: String
    var trigger: Trigger
    var choreography: Choreography

    static func parse(_ data: Data) throws -> SneakSpec {
        let root = try EncounterMetadata.root(data)
        let metadata = try EncounterMetadata.parse(root, builtIn: true)
        let trigger = root["trigger"] as? [String: Any], signal = trigger?["signal"] as? [String: Any]
        let moves = root["choreography"] as? [String: Any] ?? [:]
        guard moves["style"] as? String == "back-and-forth", moves["pattern"] as? String == "sneak" else {
            throw EncounterError("choreography", "back-and-forth with pattern sneak")
        }
        func value(_ key: String, least: Double = 0) throws -> Double {
            guard let value = number(moves[key]), value >= least else {
                throw EncounterError("choreography.\(key)", "a number of at least \(least)")
            }
            return value
        }
        guard let assets = root["assets"] as? [Any], assets.count == 1,
              let look = (assets[0] as? [String: Any])?["look"] as? String, look == "crab" else {
            throw EncounterError("assets", "one native look, crab")
        }
        let wait = (moves["waitSeconds"] as? [Any])?.compactMap(number)
        guard let wait, wait.count == 2, wait[0] <= wait[1] else {
            throw EncounterError("choreography.waitSeconds", "a range")
        }
        var sources: [String] = [], states: [String] = [], linger = 0.0
        if let signal {
            guard let list = signal["sources"] as? [String], let wanted = signal["states"] as? [String],
                  let seconds = number(trigger?["lingerSeconds"]), seconds >= 0 else {
                throw EncounterError("trigger.signal", "sources, states and lingerSeconds")
            }
            sources = list
            states = wanted
            linger = seconds
        }
        let idle = try (trigger?["idle"] as? [String: Any]).map(Idle.parse)
        guard signal != nil || idle != nil else { throw EncounterError("trigger", "needs signal or idle") }
        // The guest may come into the empty left part of the cat's box, up to a footprint deep.
        let far = try value("farDistance"), near = try value("nearDistance", least: -Double(CrabRenderer.footprint.width))
        var choreography = Choreography(
            farDistance: CGFloat(far), nearDistance: CGFloat(near),
            waitSeconds: wait[0]...wait[1], approachSpeed: CGFloat(try value("approachSpeed")),
            retreatSpeed: CGFloat(try value("retreatSpeed")), reactSeconds: try value("reactSeconds"),
            settleSeconds: try value("settleSeconds"), resumeSeconds: try value("resumeSeconds"))
        func range(_ key: String) throws -> ClosedRange<Double> {
            guard let pair = (moves[key] as? [Any])?.compactMap(number), pair.count == 2, 0 < pair[0],
                  pair[0] <= pair[1] else { throw EncounterError("choreography.\(key)", "a range") }
            return pair[0]...pair[1]
        }
        choreography.stepSeconds = try range("stepSeconds")
        choreography.pauseSeconds = try range("pauseSeconds")
        choreography.peekEverySeconds = try range("peekEverySeconds")
        choreography.peekSeconds = try range("peekSeconds")
        choreography.stareSeconds = try value("stareSeconds")
        choreography.dashChance = min(try value("dashChance"), 1)
        choreography.dashSpeed = CGFloat(try value("dashSpeed"))
        choreography.dashSeconds = try range("dashSeconds")
        guard near < far, choreography.approachSpeed > 0,
              choreography.retreatSpeed > 0 else {
            throw EncounterError("choreography", "distances or speeds")
        }
        return SneakSpec(metadata: metadata, look: look,
                     trigger: Trigger(sources: Set(sources), states: Set(states), lingerSeconds: linger, idle: idle),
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

    static func pass(_ entries: [Entry], now: TimeInterval, log: inout SignalLog) -> [Signal] {
        if entries.count > maxEntries { log.limit() }
        let named = entries.prefix(maxEntries)
            .filter { matches(namePattern, $0.name) != nil }
            .sorted { $0.modified != $1.modified ? $0.modified > $1.modified : $0.name < $1.name }
        if named.count > maxReads { log.limit() }
        return named.prefix(maxReads).compactMap { entry -> Signal? in
            guard entry.size <= maxBytes, let data = entry.contents(), data.count <= maxBytes,
                  let signal = signal(entry.name, data, now: now) else {
                log.ignore(entry.name)
                return nil
            }
            return signal
        }.sorted { $0.file < $1.file }
    }

    static func pass(directory: URL, now: TimeInterval, log: inout SignalLog) -> [Signal] {
        let keys: [URLResourceKey] = [.contentModificationDateKey, .fileSizeKey]
        guard let walk = FileManager.default.enumerator(at: directory, includingPropertiesForKeys: keys,
                                                        options: [.skipsSubdirectoryDescendants]) else { return [] }
        var entries: [Entry] = []
        // One past the limit, so a full directory is noticed.
        while entries.count <= maxEntries, let url = walk.nextObject() as? URL {
            let values = try? url.resourceValues(forKeys: Set(keys))
            entries.append(Entry(name: url.lastPathComponent,
                                 modified: values?.contentModificationDate?.timeIntervalSince1970 ?? 0,
                                 size: values?.fileSize ?? Int.max) {
                guard let handle = try? FileHandle(forReadingFrom: url) else { return nil }
                defer { try? handle.close() }
                return try? handle.read(upToCount: maxBytes + 1)
            })
        }
        return pass(entries, now: now, log: &log)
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

// Section 2.5: each ignored file is logged at most once, and hitting a limit once. Names stay out of the log.
struct SignalLog {
    private let write: (String) -> Void
    private var ignored: Set<String> = []
    private var limitLogged = false

    init(_ write: @escaping (String) -> Void = { NSLog("%@", $0) }) { self.write = write }

    mutating func limit() {
        guard !limitLogged else { return }
        limitLogged = true
        write("MeltyCat: Encounters reader reached a directory or candidate limit.")
    }

    mutating func ignore(_ name: String) {
        guard ignored.count < SignalReader.maxEntries, ignored.insert(name).inserted else { return }
        write("MeltyCat: Encounters ignored an unreadable, invalid or expired signal.")
    }
}

// Turns the valid signals into the guest's presence (section 3.2).
struct EncounterTrigger {
    enum Presence: String { case absent, present, lingering }

    let trigger: SneakSpec.Trigger
    private(set) var presence = Presence.absent
    // The tool whose signal brought the guest, kept while it lingers.
    private(set) var source: String?
    private var lingerFrom: TimeInterval?

    init(_ trigger: SneakSpec.Trigger) { self.trigger = trigger }

    func matches(_ signal: Signal) -> Bool { trigger.sources.contains(signal.source) && trigger.states.contains(signal.state) }

    mutating func update(_ signals: [Signal], now: TimeInterval) -> Presence {
        if let match = signals.first(where: matches) {
            presence = .present
            source = match.source
            lingerFrom = nil
        } else if presence != .absent && lingerFrom == nil {
            presence = .lingering
            lingerFrom = now
        }
        if presence == .lingering, let lingerFrom, now - lingerFrom >= trigger.lingerSeconds {
            presence = .absent
            source = nil
            self.lingerFrom = nil
        }
        return presence
    }
}

// The last time any tool was heard from, by this Mac's clock, for the window's self-test line. Memory only.
struct HeardSignals {
    struct Last: Equatable {
        var source: String
        var at: TimeInterval
    }

    let trigger: EncounterTrigger
    private(set) var last: Last?

    init(_ trigger: SneakSpec.Trigger) { self.trigger = EncounterTrigger(trigger) }

    mutating func note(_ signals: [Signal], at now: TimeInterval) {
        guard let signal = signals.first(where: trigger.matches) ?? signals.first else { return }
        last = Last(source: signal.source, at: now)
    }
}

// Where the idle trigger's chances come from: random in the app, scripted in replays.
protocol IdleDice {
    mutating func hit(_ chance: Double) -> Bool
    mutating func rounds(_ range: ClosedRange<Int>) -> Int
    mutating func cooldown(_ range: ClosedRange<Double>) -> Double
}

struct RandomDice: IdleDice {
    private var random: AnyGenerator

    init(_ random: any RandomNumberGenerator = SystemRandomNumberGenerator()) { self.random = AnyGenerator(base: random) }

    mutating func hit(_ chance: Double) -> Bool { Double.random(in: 0..<1, using: &random) < chance }
    mutating func rounds(_ range: ClosedRange<Int>) -> Int { Int.random(in: range, using: &random) }
    mutating func cooldown(_ range: ClosedRange<Double>) -> Double { Double.random(in: range, using: &random) }
}

// The idle trigger (section 3.3): while the cat sleeps by real idle, one roll per sleep brings a guest for a few
// rounds. Any guest's exit starts a cooldown, so one never bounces straight back. It reads the cat's real sleep and
// never moves it.
struct IdleTrigger {
    var rule: SneakSpec.Idle
    private(set) var dice: any IdleDice
    // Switching Encounters on makes the first roll a sure hit; it waits until a roll can happen.
    private var certain: Bool
    private(set) var roundsLeft = 0
    private var asleepFor: Double = 0
    private var rolled = false
    private var cooldownLeft: Double = 0

    init(_ rule: SneakSpec.Idle, firstVisitCertain: Bool, dice: any IdleDice = RandomDice()) {
        self.rule = rule
        certain = firstVisitCertain
        self.dice = dice
    }

    // `signal` is the signal trigger's presence; `guestOut` is true once the guest is fully gone. A pause (screen
    // sleep, session lock) holds everything.
    // `deep` is whether a guest may come now: only to a deeply sleeping cat. It defaults to `asleep`, as the shared
    // replays have it.
    mutating func update(dt: Double, asleep: Bool, deep: Bool? = nil, signal: EncounterTrigger.Presence, guestOut: Bool,
                         fits: Bool, reduceMotion: Bool, paused: Bool) -> EncounterTrigger.Presence {
        guard !paused else { return roundsLeft > 0 ? .present : signal }
        let deep = deep ?? asleep
        if asleep {
            asleepFor += dt
        } else {
            // Waking for real lets the current round finish and no more.
            asleepFor = 0
            rolled = false
            roundsLeft = min(roundsLeft, 1)
        }
        // A still guest finishes no rounds.
        if reduceMotion { roundsLeft = 0 }
        if guestOut { cooldownLeft = max(0, cooldownLeft - dt) }
        if roundsLeft == 0 && signal == .absent && guestOut && fits && !reduceMotion && cooldownLeft == 0
            && asleepFor >= rule.asleepSeconds && deep && !rolled {
            rolled = true
            if dice.hit(rule.chance) || certain { roundsLeft = dice.rounds(rule.rounds) }
            certain = false
        }
        return roundsLeft > 0 ? .present : signal
    }

    mutating func roundEnded() { roundsLeft = max(0, roundsLeft - 1) }

    // The player sent the guest home: the visit is over, whatever rounds were left.
    mutating func shooed() { roundsLeft = 0 }

    // The guest has gone, whatever brought it.
    mutating func left() {
        cooldownLeft = dice.cooldown(rule.cooldownSeconds)
        rolled = false
    }
}

// The guest's loop (section 5), in its sneaking form: the cat dozes, the guest creeps closer only while the cat's
// eyes are shut, the cat peeks now and then, and once the guest is right beside it the cat springs up and the guest
// bolts home. Distances are cat units left of the cat's box.
struct GuestChoreography {
    enum Phase { case hidden, entering, waiting, sneaking, near, retreating, settling, frozen, leaving }

    // What the guest asks of the cat.
    enum Ask: Equatable {
        case doze
        case peek
        case attend(Int)
    }

    struct Frame: Equatable {
        var visible: Bool
        var distance: CGFloat
        var ask: Ask?
    }

    // How far beyond the far point the guest walks in from and out to, and how much faster than it creeps.
    static let offstage: CGFloat = 40
    static let strollFactor: CGFloat = 2
    // A new guest holds still this long before it moves.
    static let entranceHold = 1.0
    // After its watch at home, the cat calms down a level at a time: level 1, then merely watching, then dozing.
    static let calmDown = 1.8
    static let watchSeconds = 1.0
    // The run home: full speed within this long, and braking over the last stretch to stop right at home.
    static let boltSeconds = 0.12
    static let brakeDistance: CGFloat = 40
    // A peek the cat holds open longer than this makes the guest hold its breath; the bubble pops this fast.
    static let breathHold = 4.0
    static let popSeconds = 0.16
    // Shooed by the player's shake, the guest stands stock-still this long before it walks home.
    static let freezeSeconds = 0.8

    let choreography: SneakSpec.Choreography
    private var random: AnyGenerator
    private(set) var phase = Phase.hidden
    // Rounds finished: home, watched, and back to waiting.
    private(set) var rounds = 0
    // The cat's eyes have stayed shut long enough for the guest to relax: to creep, and to blink.
    private(set) var atEase = false
    private var placed = false
    private var distance: CGFloat = 0
    private var timer: Double = 0
    private var braceHeld: Double = 0
    private var stareLeft: Double = 0
    // Waiting for the cat to be properly asleep again, and for its attention to come back.
    private var settleLeft: Double = 0
    private var attentionLeft: Double = 0
    private var attending = false
    private var stepLeft: Double = 0
    private var dashing = false
    private var runSpeed: CGFloat = 0
    private var pauseLeft: Double = 0
    private var peekIn: Double = 0
    private var peekLeft: Double = 0
    private var breathWatch: Double?
    // Drawing only: how long the bubble has shown, and how far its pop has gone (0 to 1).
    private(set) var bubbleAge: Double = 0
    private(set) var bubblePop: Double = 0

    init(_ choreography: SneakSpec.Choreography, random: any RandomNumberGenerator = SystemRandomNumberGenerator()) {
        self.choreography = choreography
        self.random = AnyGenerator(base: random)
    }

    private mutating func draw(_ range: ClosedRange<Double>) -> Double { Double.random(in: range, using: &random) }

    private mutating func drawStep() {
        dashing = Double.random(in: 0..<1, using: &random) < choreography.dashChance
        stepLeft = draw(dashing ? choreography.dashSeconds : choreography.stepSeconds)
    }

    mutating func shoo() {
        guard phase != .hidden && phase != .leaving && phase != .frozen else { return }
        phase = .frozen
        timer = Self.freezeSeconds
    }

    mutating func advance(dt: Double, presence: EncounterTrigger.Presence, catLooking: Bool, attentionOnGuest: Bool,
                          bracedAtGuest: Bool, room: CGFloat?, reduceMotion: Bool) -> Frame {
        let c = choreography
        let wanted = presence != .absent
        let far = min(c.farDistance, room ?? 0)
        let fits = room.map { $0 >= c.nearDistance } ?? false
        let outside = min(far + Self.offstage, room ?? 0)

        if !wanted {
            if phase != .hidden && phase != .leaving && phase != .frozen { phase = reduceMotion ? .hidden : .leaving }
        } else if phase == .hidden || phase == .leaving {
            // A new guest appears at the far point once the perch is known; one called back while leaving walks there.
            if phase == .hidden { placed = false }
            phase = .entering
        }
        if reduceMotion {
            if phase == .leaving { phase = .hidden }
            if phase != .hidden {
                phase = .waiting
                distance = far
            }
        }
        atEase = false
        guard phase != .hidden else { return Frame(visible: false, distance: distance, ask: nil) }
        // Without room the guest is hidden and everything waits.
        guard fits else { return Frame(visible: false, distance: distance, ask: nil) }
        if !placed {
            distance = far
            placed = true
            settleLeft = max(settleLeft, Self.entranceHold)
        }
        if reduceMotion { return Frame(visible: true, distance: far, ask: nil) }

        // The guest moves only while the cat's eyes are shut, and gives a freshly closed pair resumeSeconds.
        if catLooking {
            settleLeft = c.resumeSeconds
        } else {
            settleLeft = max(0, settleLeft - dt)
        }
        let unseen = !catLooking && settleLeft == 0
        atEase = unseen
        if attending && !attentionOnGuest {
            attentionLeft = c.resumeSeconds
        } else if attentionOnGuest {
            attentionLeft = max(0, attentionLeft - dt)
        }
        attending = attentionOnGuest
        let ready = attentionOnGuest && attentionLeft == 0
        let step = CGFloat(dt)
        switch phase {
        case .hidden:
            break
        case .entering:
            if unseen {
                // A guest called back while leaving may be nearer than the far point.
                let move = c.approachSpeed * Self.strollFactor * step
                distance = distance > far ? max(far, distance - move) : min(far, distance + move)
            }
            if distance == far {
                phase = .waiting
                timer = draw(c.waitSeconds)
            }
        case .waiting:
            distance = min(distance, far)
            if unseen { timer -= dt }
            if timer <= 0 {
                phase = .sneaking
                drawStep()
                peekIn = draw(c.peekEverySeconds)
                peekLeft = 0
            }
        case .sneaking:
            if peekLeft > 0 {
                peekLeft -= dt
                if peekLeft <= 0 { peekIn = draw(c.peekEverySeconds) }
            } else if unseen {
                peekIn -= dt
                if peekIn <= 0 { peekLeft = draw(c.peekSeconds) }
            }
            if unseen && peekLeft <= 0 {
                if stepLeft > 0 {
                    distance = max(c.nearDistance, distance - (dashing ? c.dashSpeed : c.approachSpeed) * step)
                    stepLeft -= dt
                    if stepLeft <= 0 { pauseLeft = draw(c.pauseSeconds) }
                } else {
                    pauseLeft -= dt
                    if pauseLeft <= 0 { drawStep() }
                }
            }
            if distance <= c.nearDistance {
                phase = .near
                braceHeld = 0
                stareLeft = c.stareSeconds
                peekLeft = 0
            }
        case .near:
            if stareLeft > 0 {
                if ready { stareLeft -= dt }
                braceHeld = 0
            } else {
                braceHeld = ready && bracedAtGuest ? braceHeld + dt : 0
            }
            if braceHeld > 0 && braceHeld >= c.reactSeconds - 1e-9 {
                phase = .retreating
                runSpeed = 0
            }
        case .retreating:
            // Constant braking that ends at rest exactly at home, never slower than a crawl so it gets there.
            let braking = max(sqrt(c.retreatSpeed * c.retreatSpeed / Self.brakeDistance * (far - distance)), 3)
            runSpeed = min(runSpeed + c.retreatSpeed / CGFloat(Self.boltSeconds) * step, c.retreatSpeed, braking)
            distance = min(far, distance + runSpeed * step)
            if far - distance < 0.05 { distance = far }
            if distance >= far {
                phase = .settling
                timer = c.settleSeconds + Self.calmDown
            }
        case .settling:
            timer -= dt
            if timer <= 0 {
                phase = .waiting
                timer = draw(c.waitSeconds)
                rounds += 1
            }
        case .frozen:
            timer -= dt
            if timer <= 0 { phase = .leaving }
        case .leaving:
            distance = min(outside, distance + c.approachSpeed * Self.strollFactor * step)
            if distance >= outside { phase = .hidden }
        }

        holdBreath(watching: catLooking, dt: dt)

        let ask: Ask?
        switch phase {
        case .hidden, .leaving, .frozen: ask = nil
        case .entering, .waiting: ask = .doze
        case .sneaking: ask = peekLeft > 0 ? .peek : .doze
        // Springing up from a doze: level 2 straight away, unless the player has just taken the cat.
        case .near: ask = .attend(stareLeft <= 0 && (ready || !attending && attentionLeft == 0) ? 2 : 1)
        case .retreating: ask = .attend(2)
        case .settling: ask = .attend(timer > Self.calmDown ? 2 : timer > Self.watchSeconds ? 1 : 0)
        }
        return Frame(visible: phase != .hidden, distance: distance, ask: ask)
    }

    // Only a peek starts the count, and the eyes may stay open while it winds down. Closing them before the count
    // runs out leaves no bubble; closing them on a bubble pops it.
    private mutating func holdBreath(watching: Bool, dt: Double) {
        guard phase == .sneaking else {
            breathWatch = nil
            bubbleAge = 0
            bubblePop = 0
            return
        }
        if bubblePop > 0 || (!watching && bubbleAge > 0) {
            bubblePop += dt / Self.popSeconds
            if bubblePop >= 1 { bubbleAge = 0; bubblePop = 0 }
        } else if bubbleAge > 0 {
            bubbleAge += dt
        } else if !watching {
            breathWatch = nil
        } else if let watched = breathWatch {
            breathWatch = watched + dt
            bubbleAge = max(0, watched + dt - Self.breathHold)
            if bubbleAge > 0 { breathWatch = nil }
        } else if peekLeft > 0 {
            breathWatch = 0
        }
    }
}

// What lets the crab on stage: it comes only to a deeply sleeping cat, stays while it is wanted, and goes home once
// the cat is roused, until the cat next sleeps deeply. Whatever roused the cat is the cat's business; only a cat
// hunting the pointer makes the crab freeze first. It reads the cat's sleep and never moves it.
struct VisitGate {
    private var admitted = false
    // The cat was roused and the guest sent home on this update.
    private(set) var woken = false
    // And the player's hunt did it, so the guest freezes before it goes.
    private(set) var shooed = false

    // `home`: the guest is hidden or walking home. `onStage`: it is out and playing.
    mutating func update(_ presence: EncounterTrigger.Presence, deepAsleep: Bool, home: Bool, onStage: Bool,
                         playerHunting: Bool, roused: Bool = false) -> EncounterTrigger.Presence {
        woken = false
        shooed = false
        if presence == .absent {
            admitted = false
        } else if admitted && onStage && (roused || playerHunting) {
            admitted = false
            woken = true
            shooed = playerHunting
        } else if !admitted && deepAsleep && home {
            admitted = true
        }
        return admitted ? presence : .absent
    }
}

// The crab driven from the signal directory, owned by the app while Encounters is enabled.
struct EncounterRuntime {
    struct Guest: Equatable {
        var distance: CGFloat
        var walk: CGFloat
        var blink: CGFloat
        var alpha: CGFloat
        var bubbleAge: CGFloat
        var bubblePop: CGFloat
        // How far left of the cat's box the overlay must reach, in cat units.
        var extent: CGFloat
        // Where the cat looks, in cat-local coordinates.
        var target: CGPoint {
            CGPoint(x: -distance - CrabRenderer.footprint.width / 2,
                    y: CGFloat(CatGeometry.cornerY) - CrabRenderer.footprint.height / 2)
        }
    }

    // Why a guest is on screen, for the window.
    enum Visit: Equatable {
        case none
        case asleep
        case signal(String)
    }

    static let pollInterval: TimeInterval = 2

    // The install guide as bundled with the app (CONTRACT section 6), for the window's copy button.

    static func guide(in encounters: URL) -> String? {

        try? String(contentsOf: encounters.appendingPathComponent("GUIDE.md"), encoding: .utf8)

    }

    // The window's status: whether a guest is here and why, then when a tool was last heard from.
    static func statusLines(_ text: EncountersText, enabled: Bool, visit: Visit, heard: HeardSignals.Last?,
                            now: TimeInterval) -> [String] {
        guard enabled else { return [text.off] }
        func tool(_ source: String) -> String { ["claude-code": "Claude Code", "codex": "Codex"][source] ?? source }
        let first: String
        switch visit {
        case .none: first = text.on
        case .asleep: first = text.asleep
        case .signal(let source): first = text.cameWith(tool(source))
        }
        guard let heard else { return [first, text.notHeard] }
        return [first, text.heard(tool(heard.source), minutes: Int(max(0, now - heard.at) / 60))]
    }

    let scene: SneakSpec
    private(set) var visit = Visit.none
    private var heard: HeardSignals
    var lastHeard: HeardSignals.Last? { heard.last }
    private var trigger: EncounterTrigger
    private var idle: IdleTrigger?
    private var gate = VisitGate()
    private var loop: GuestChoreography
    private var signals: [Signal] = []
    private var log = SignalLog()
    private var nextPoll = -TimeInterval.infinity
    private var lastTime: TimeInterval?
    private var lastDistance: CGFloat?
    private var walk: CGFloat = 0
    private var blink = CrabBlink()

    init(scene: SneakSpec, firstVisitCertain: Bool) {
        self.scene = scene
        trigger = EncounterTrigger(scene.trigger)
        heard = HeardSignals(scene.trigger)
        idle = scene.trigger.idle.map { IdleTrigger($0, firstVisitCertain: firstVisitCertain) }
        loop = GuestChoreography(scene.choreography)
    }

    static func load(firstVisitCertain: Bool) -> EncounterRuntime? {
        guard let url = Bundle.main.resourceURL?.appendingPathComponent("encounters/crab.meltyencounter"),
              let data = try? Data(contentsOf: url), let scene = try? SneakSpec.parse(data) else { return nil }
        return EncounterRuntime(scene: scene, firstVisitCertain: firstVisitCertain)
    }

    // No guest is out, so the stage is free for another encounter.
    var stageFree: Bool { loop.phase == .hidden }

    // After the screens wake, read the signals before anything else moves.
    mutating func pollSoon() { nextPoll = -.infinity }

    // `now` is the frame clock; signal times are wall-clock seconds since 1970.
    // While the session is locked everything holds where it is.
    mutating func advance(now: TimeInterval, wallClock: TimeInterval, asleep: Bool, deepAsleep: Bool,
                          playerHunting: Bool, roused: Bool = false, locked: Bool, catLooking: Bool,
                          attentionOnGuest: Bool,
                          bracedAtGuest: Bool, room: CGFloat?, reduceMotion: Bool)
        -> (guest: Guest?, ask: GuestChoreography.Ask?) {
        if now >= nextPoll && !locked {
            signals = SignalReader.directory.map { SignalReader.pass(directory: $0, now: wallClock, log: &log) } ?? []
            heard.note(signals, at: wallClock)
            nextPoll = now + Self.pollInterval
        }
        // Long gaps (a stalled frame, a sleeping display) never fast-forward the choreography.
        let dt = locked ? 0 : min(max(now - (lastTime ?? now), 0), 0.1)
        lastTime = now
        var presence = trigger.update(signals, now: wallClock)
        let wasOut = loop.phase == .hidden
        if idle != nil {
            let fits = room.map { $0 >= scene.choreography.nearDistance } ?? false
            presence = idle!.update(dt: dt, asleep: asleep, deep: deepAsleep, signal: presence, guestOut: wasOut,
                                    fits: fits, reduceMotion: reduceMotion, paused: locked)
        }
        let home = loop.phase == .hidden || loop.phase == .leaving
        let onStage = !home && loop.phase != .frozen
        presence = gate.update(presence, deepAsleep: deepAsleep, home: home, onStage: onStage,
                               playerHunting: playerHunting, roused: roused)
        if gate.shooed { loop.shoo() }
        if gate.woken { idle?.shooed() }
        let rounds = loop.rounds
        let frame = loop.advance(dt: dt, presence: presence, catLooking: catLooking, attentionOnGuest: attentionOnGuest,
                                 bracedAtGuest: bracedAtGuest, room: room, reduceMotion: reduceMotion)
        if loop.rounds > rounds { idle?.roundEnded() }
        if !wasOut && loop.phase == .hidden { idle?.left() }
        guard frame.visible, let room else {
            lastDistance = nil
            visit = .none
            return (nil, nil)
        }
        if loop.phase == .leaving {
            visit = .none
        } else if let source = trigger.source {
            visit = .signal(source)
        } else if (idle?.roundsLeft ?? 0) > 0 {
            visit = .asleep
        }
        if let lastDistance { walk += abs(frame.distance - lastDistance) * 0.9 }
        let blink = self.blink.advance(dt: dt, watched: !loop.atEase)
        lastDistance = frame.distance
        let far = min(scene.choreography.farDistance, room)
        let alpha = min(max(1 - (frame.distance - far) / GuestChoreography.offstage, 0), 1)
        let extent = min(room, far + GuestChoreography.offstage) + CrabRenderer.footprint.width + 2
        return (Guest(distance: frame.distance, walk: walk, blink: blink, alpha: alpha,
                      bubbleAge: CGFloat(loop.bubbleAge), bubblePop: CGFloat(loop.bubblePop), extent: extent), frame.ask)
    }
}
