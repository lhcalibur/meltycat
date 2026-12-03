import CoreGraphics
import Foundation

// The shared signal replays, the Crab's Encounter file, and the approach-retreat loop (encounters/CONTRACT.md).
func encounterTests(_ encounters: URL) {
    replayTests(encounters.appendingPathComponent("replays"))
    let sceneData = try? Data(contentsOf: encounters.appendingPathComponent("crab/crab.meltyencounter"))
    guard let sceneData, let scene = try? SneakSpec.parse(sceneData) else {
        check(false, "encounters: crab/crab.meltyencounter parses")
        return
    }
    check(scene.look == "crab" && scene.trigger.lingerSeconds == 4, "encounters: fixture trigger and look")
    check(scene.choreography.waitSeconds.lowerBound > 0 && scene.choreography.nearDistance < scene.choreography.farDistance,
          "encounters: fixture choreography")
    check((try? SneakSpec.parse(Data("{\"format\":\"meltycat-encounter\",\"formatVersion\":2}".utf8))) == nil,
          "encounters: a newer format is refused")
    if var json = try? JSONSerialization.jsonObject(with: sceneData) as? [String: Any],
       var moves = json["choreography"] as? [String: Any] {
        moves["peekSeconds"] = nil
        json["choreography"] = moves
        let missing = try? JSONSerialization.data(withJSONObject: json)
        check(missing.flatMap { try? SneakSpec.parse($0) } == nil, "encounters: every choreography field is required")
    }
    if var json = try? JSONSerialization.jsonObject(with: sceneData) as? [String: Any],
       var trigger = json["trigger"] as? [String: Any] {
        trigger["signal"] = nil
        trigger["lingerSeconds"] = nil
        json["trigger"] = trigger
        let idleOnly = try? JSONSerialization.data(withJSONObject: json)
        check(idleOnly.flatMap { try? SneakSpec.parse($0) } != nil, "encounters: an idle-only trigger needs no lingerSeconds")
        trigger["signal"] = ["sources": ["codex"], "states": ["working"]]
        json["trigger"] = trigger
        let lingerless = try? JSONSerialization.data(withJSONObject: json)
        check(lingerless.flatMap { try? SneakSpec.parse($0) } == nil, "encounters: a signal trigger needs lingerSeconds")
    }

    readerLogTests()
    crabTests()
    blinkTests()
    choreographyTests(scene.choreography)
    idleTests(scene.choreography)
    encounterStatusTests()
    check(scene.trigger.idle != nil, "encounters: the fixture has an idle trigger")
    check(EncounterRuntime.guide(in: encounters) == (try? String(contentsOf: encounters.appendingPathComponent("GUIDE.md"))),
          "encounters: the install guide is read unchanged")
    check(EncounterRuntime.guide(in: encounters.appendingPathComponent("crab")) == nil, "encounters: no guide, nothing to copy")
    idleReplayTests(encounters.appendingPathComponent("replays/idle"))
    encounterStatusLineTests()
}

private func replayTests(_ directory: URL) {
    let files = (try? FileManager.default.contentsOfDirectory(at: directory, includingPropertiesForKeys: nil))?
        .filter { $0.pathExtension == "json" }.sorted { $0.lastPathComponent < $1.lastPathComponent } ?? []
    check(files.count >= 10, "replays: found \(files.count)")
    let stamp = ISO8601DateFormatter()
    for url in files {
        let name = url.lastPathComponent
        guard let data = try? Data(contentsOf: url),
              let replay = try? JSONSerialization.jsonObject(with: data) as? [String: Any],
              let start = (replay["start"] as? String).flatMap(stamp.date(from:))?.timeIntervalSince1970,
              let config = replay["trigger"] as? [String: Any],
              let signal = config["signal"] as? [String: Any],
              let sources = signal["sources"] as? [String], let states = signal["states"] as? [String],
              let linger = config["lingerSeconds"] as? Double,
              let steps = replay["steps"] as? [[String: Any]] else {
            check(false, "replay \(name) loads")
            continue
        }
        let sceneTrigger = SneakSpec.Trigger(sources: Set(sources), states: Set(states), lingerSeconds: linger)
        var files: [String: (data: Data, modified: TimeInterval)] = [:]
        var trigger = EncounterTrigger(sceneTrigger)
        var log = SignalLog { _ in }
        for (index, step) in steps.enumerated() {
            let now = start + (step["at"] as? Double ?? 0)
            if let file = step["write"] as? String {
                let body: Data
                if let text = step["text"] as? String {
                    body = Data(text.utf8)
                } else {
                    body = (try? JSONSerialization.data(withJSONObject: step["snapshot"] ?? [:])) ?? Data()
                }
                files[file] = (body, now)
            } else if let file = step["remove"] as? String {
                files[file] = nil
            } else if step["restartReader"] as? Bool == true {
                trigger = EncounterTrigger(sceneTrigger)
            }
            let entries = files.map { file in
                SignalReader.Entry(name: file.key, modified: file.value.modified, size: file.value.data.count) {
                    file.value.data
                }
            }
            let signals = SignalReader.pass(entries, now: now, log: &log)
            let presence = trigger.update(signals, now: now)
            if let expect = step["expect"] as? [String: Any] {
                let valid = signals.map(\.file)
                check(valid == (expect["valid"] as? [String] ?? []),
                      "replay \(name) step \(index): valid \(valid), expected \(expect["valid"] ?? "")")
                check(presence.rawValue == expect["guest"] as? String,
                      "replay \(name) step \(index): guest \(presence), expected \(expect["guest"] ?? "")")
            }
        }
    }
}

private func readerLogTests() {
    let now = 2_000_000_000.0
    let stamp = ISO8601DateFormatter().string(from: Date(timeIntervalSince1970: now))
    func snapshot(_ name: String, ttl: Int = 60) -> Data {
        let parts = name.split(separator: ".")
        return Data("""
            {"protocol":"meltycat-signal","protocolVersion":1,"source":"\(parts[0])","instance":"\(parts[1])",\
            "state":"working","updatedAt":"\(stamp)","ttlSeconds":\(ttl)}
            """.utf8)
    }
    func entry(_ name: String, _ data: Data, modified: TimeInterval = 0) -> SignalReader.Entry {
        SignalReader.Entry(name: name, modified: modified, size: data.count) { data }
    }
    var lines: [String] = []
    var log = SignalLog { lines.append($0) }
    let good = entry("claude-code.a.json", snapshot("claude-code.a.json"))
    let broken = entry("claude-code.b.json", Data("{".utf8))
    let big = entry("claude-code.c.json", Data(count: SignalReader.maxBytes + 1))
    for _ in 0..<3 { _ = SignalReader.pass([good, broken, big], now: now, log: &log) }
    check(lines.count == 2, "reader: each invalid file is logged once, \(lines)")
    check(!lines.joined().contains("claude-code"), "reader: log lines leave out file names")
    _ = SignalReader.pass([good], now: now + 120, log: &log)
    check(lines.count == 3, "reader: a file that expires is logged once more, \(lines.count)")

    lines = []
    log = SignalLog { lines.append($0) }
    let many = (0..<(SignalReader.maxReads + 1)).map { entry("claude-code.s\($0).json", snapshot("claude-code.s\($0).json"), modified: Double($0)) }
    for _ in 0..<2 { _ = SignalReader.pass(many, now: now, log: &log) }
    check(lines.count == 1, "reader: hitting the read limit is logged once, \(lines)")
    let crowd = (0..<(SignalReader.maxEntries + 1)).map { entry("note\($0).txt", Data()) }
    _ = SignalReader.pass(crowd, now: now, log: &log)
    check(lines.count == 1, "reader: limits share one log line, \(lines)")
}

private struct Stage {
    var loop: GuestChoreography
    // A stand-in cat: asleep while asked to doze, eyes open otherwise; the player can take it at any time.
    var stolen = false
    var braced = false
    var room: CGFloat? = 400
    var reduceMotion = false
    var presence = EncounterTrigger.Presence.present
    var frame = GuestChoreography.Frame(visible: false, distance: 0, ask: nil)
    var history: [GuestChoreography.Frame] = []

    init(_ choreography: SneakSpec.Choreography, seed: UInt64 = 3) {
        loop = GuestChoreography(choreography, random: SplitMix64(state: seed))
    }

    var attention: Bool {
        if stolen { return false }
        if case .attend? = frame.ask { return true }
        return false
    }

    mutating func tick() {
        let looking = stolen || frame.ask != .doze
        frame = loop.advance(dt: 1.0 / 60, presence: presence, catLooking: looking, attentionOnGuest: attention,
                             bracedAtGuest: braced, room: room, reduceMotion: reduceMotion)
        history.append(frame)
    }

    @discardableResult
    mutating func run(_ seconds: Double) -> Double {
        let frames = Int((seconds * 60).rounded(.up))
        for _ in 0..<max(frames, 1) { tick() }
        return Double(max(frames, 1)) / 60
    }

    @discardableResult
    mutating func until(_ phase: GuestChoreography.Phase, within seconds: Double = 120) -> Double {
        var frames = 0
        while loop.phase != phase && frames < Int(seconds * 60) {
            tick()
            frames += 1
        }
        return Double(frames) / 60
    }
}

private func choreographyTests(_ c: SneakSpec.Choreography) {
    // Absent: nothing to show, nothing asked.
    do {
        var s = Stage(c)
        s.presence = .absent
        s.run(1)
        check(!s.frame.visible && s.frame.ask == nil && s.loop.phase == .hidden, "loop: absent stays hidden")
    }

    // The game: the guest appears at the far point and the cat is put to sleep; the guest creeps closer in steps
    // and hesitations, frozen whenever the cat peeks; beside the cat, the cat stares at level 1, springs up, and
    // the guest bolts home, where both hold still while the cat watches before it dozes off again.
    do {
        var c = c
        c.stareSeconds = 1.2
        c.dashChance = 0
        var s = Stage(c)
        // The first frames may come before the perch is known.
        s.room = nil
        s.run(0.3)
        s.room = 400
        s.run(1.0 / 60)
        check(s.frame.visible && s.frame.ask == .doze && abs(s.frame.distance - c.farDistance) < 0.01,
              "loop: appears at the far point and puts the cat to sleep, \(s.frame.distance)")
        check(!s.loop.atEase, "loop: not at ease until the cat's eyes have stayed shut")
        let appeared = s.frame.distance
        s.run(GuestChoreography.entranceHold - 0.05)
        check(s.frame.distance == appeared && !s.loop.atEase, "loop: holds still a moment after appearing")
        s.until(.waiting)
        check(abs(s.frame.distance - c.farDistance) < 0.01 && s.frame.ask == .doze, "loop: waits at the far point")
        let waited = s.until(.sneaking)
        check(s.loop.atEase, "loop: at ease once the cat sleeps")
        // The wait only runs once the cat's eyes have stayed shut for resumeSeconds.
        check(waited >= c.waitSeconds.lowerBound - 0.05 && waited <= c.waitSeconds.upperBound + c.resumeSeconds + 0.05,
              "loop: wait drawn from waitSeconds, \(waited)")
        let from = s.history.count
        s.until(.near)
        let creep = Array(s.history[from...])
        var moving = 0, paused = 0, peeks = 0, movedWhilePeeking = 0
        for (previous, next) in zip(creep, creep.dropFirst()) {
            let moved = next.distance < previous.distance
            if moved { moving += 1 } else if next.ask == .doze { paused += 1 }
            if next.ask == .peek {
                peeks += 1
                if moved { movedWhilePeeking += 1 }
            }
        }
        check(movedWhilePeeking == 0, "loop: never moves while the cat peeks")
        check(peeks > 0 && paused > 0, "loop: the cat peeks and the guest hesitates, \(peeks) peek and \(paused) still frames")
        let expected = Int(((c.farDistance - c.nearDistance) / c.approachSpeed * 60).rounded())
        check(abs(moving - expected) <= 2, "loop: creeps at approachSpeed, \(moving) moving frames for \(expected)")
        check(abs(s.frame.distance - c.nearDistance) < 0.01, "loop: creeps right up to the cat")
        s.run(2.0 / 60)
        check(s.frame.ask == .attend(1), "loop: the cat wakes and stares at level 1")
        s.run(c.stareSeconds - 0.2)
        check(s.frame.ask == .attend(1), "loop: the stare lasts stareSeconds")
        s.run(0.3)
        check(s.frame.ask == .attend(2), "loop: then the cat springs up to level 2")
        s.run(30)
        check(s.loop.phase == .near, "loop: no timeout, the guest waits for the brace")
        s.braced = true
        let held = s.until(.retreating)
        check(abs(held - c.reactSeconds) < 0.05, "loop: freezes reactSeconds once braced, \(held)")
        s.braced = false
        s.run(1.0 / 60)
        check(s.frame.ask == .attend(2), "loop: the cat stays braced while the guest runs home")
        let runFrom = s.history.count - 2
        s.until(.settling)
        // The run home: a sudden start, full speed, then braking to a stop right at the far point.
        let run = s.history[runFrom...].map(\.distance)
        let speeds = zip(run, run.dropFirst()).map { ($1 - $0) * 60 }
        check(speeds.allSatisfy { $0 >= 0 }, "loop: runs home without turning back")
        check(abs((speeds.max() ?? 0) - c.retreatSpeed) < 0.5, "loop: reaches retreatSpeed, \(speeds.max() ?? 0)")
        check(speeds[0] < 0.5 * c.retreatSpeed && speeds[12] > 0.95 * c.retreatSpeed,
              "loop: bolts from standing to full speed in a blink, \(speeds[0]) then \(speeds[12])")
        check(speeds.suffix(3).allSatisfy { $0 < 0.3 * c.retreatSpeed }, "loop: brakes to a stop at home, \(speeds.suffix(3))")
        check(abs(s.frame.distance - c.farDistance) < 0.01 && s.frame.ask == .attend(2) && !s.loop.atEase,
              "loop: home, the cat keeps its brace and watches")
        // Then it calms down a level at a time before it dozes off: braced, level 1, merely watching, asleep.
        let start = s.history.count
        let settled = s.until(.waiting)
        let steps = s.history[start...].map(\.ask).reduce(into: [GuestChoreography.Ask?]()) { if $0.last != $1 { $0.append($1) } }
        check(steps == [.attend(2), .attend(1), .attend(0), .doze], "loop: calms down step by step, \(steps)")
        check(abs(settled - (c.settleSeconds + GuestChoreography.calmDown)) < 0.05,
              "loop: then dozes off again, \(settled)")
    }

    // A peek the cat holds open for more than 4 s makes the crab hold its breath: a bubble grows from its mouth and
    // pops the moment the cat's eyes close. Shorter peeks leave no bubble, nor does looking without a peek.
    do {
        var c = c
        c.dashChance = 0
        c.peekEverySeconds = 3...3
        c.peekSeconds = 6...6
        var s = Stage(c)
        s.until(.sneaking)
        while s.frame.ask != .peek { s.run(1.0 / 60) }
        s.run(3.9)
        check(s.loop.bubbleAge == 0, "bubble: none before 4 s of open eyes")
        s.run(0.3)
        check(s.loop.bubbleAge > 0 && s.loop.bubbleAge < 0.3, "bubble: appears after 4 s, age \(s.loop.bubbleAge)")
        while s.frame.ask == .peek { s.run(1.0 / 60) }
        let grown = s.loop.bubbleAge
        check(grown > 1.5, "bubble: grows while the eyes stay open, age \(grown)")
        s.run(1.0 / 60)
        check(s.loop.bubblePop > 0 && s.loop.bubbleAge == grown, "bubble: pops when the eyes close, age frozen")
        s.run(0.2)
        check(s.loop.bubbleAge == 0 && s.loop.bubblePop == 0, "bubble: gone once popped")
    }
    do {
        var c = c
        c.dashChance = 0
        c.peekEverySeconds = 3...3
        c.peekSeconds = 3.9...3.9
        var s = Stage(c)
        s.until(.sneaking)
        var most = 0.0
        for _ in 0..<(60 * 12) {
            s.tick()
            most = max(most, s.loop.bubbleAge + s.loop.bubblePop)
        }
        check(most == 0, "bubble: a 3.9 s peek leaves none")
    }
    do {
        var c = c
        c.peekEverySeconds = 8...8
        var s = Stage(c)
        s.until(.sneaking)
        s.stolen = true
        s.run(6)
        check(s.loop.bubbleAge == 0, "bubble: open eyes without a peek don't start one")
    }
    do {
        var c = c
        c.dashChance = 0
        c.peekEverySeconds = 3...3
        c.peekSeconds = 6...6
        var s = Stage(c)
        s.until(.sneaking)
        while s.loop.bubbleAge == 0 { s.run(1.0 / 60) }
        s.presence = .absent
        s.run(1.0 / 60)
        check(s.loop.bubbleAge == 0 && s.loop.bubblePop == 0, "bubble: cleared when the crab leaves the sneak")
    }

    // With reactSeconds 0 the guest still stares first and still needs to see the brace before it bolts.
    do {
        var c = c
        c.reactSeconds = 0
        var s = Stage(c)
        s.until(.near)
        s.run(c.stareSeconds + 1)
        check(s.loop.phase == .near && s.frame.ask == .attend(2), "loop: zero reactSeconds still waits for the brace")
        s.braced = true
        s.run(1.0 / 60)
        check(s.loop.phase == .retreating, "loop: zero reactSeconds bolts on the first braced frame")
    }

    // The player takes the cat: the creeping guest freezes and moves on once the cat's eyes have stayed shut for
    // resumeSeconds; beside the cat, level 2 waits for the cat to come back; the run home carries on regardless.
    do {
        var c = c
        c.stareSeconds = 0
        c.dashChance = 0
        var s = Stage(c)
        s.until(.sneaking)
        s.run(3)
        s.stolen = true
        let held = s.frame.distance
        s.run(3)
        check(s.frame.distance == held, "loop: freezes while the player has the cat")
        s.stolen = false
        var waited = 0.0
        while s.frame.distance == held && waited < 15 { waited += s.run(1.0 / 60) }
        check(waited >= c.resumeSeconds - 0.02 && s.frame.distance < held,
              "loop: creeps on after the cat's eyes stay shut, \(waited) s")

        s.until(.near)
        s.run(0.2)
        s.stolen = true
        s.run(0.5)
        check(s.frame.ask == .attend(1), "loop: level 2 withdrawn while the player has the cat")
        s.braced = true
        s.run(2)
        check(s.loop.phase == .near, "loop: a brace while away doesn't count")
        s.stolen = false
        s.braced = false
        s.run(c.resumeSeconds + 0.1)
        check(s.frame.ask == .attend(2), "loop: level 2 again once the cat is back")
        s.braced = true
        s.until(.retreating)
        s.braced = false
        s.stolen = true
        let from = s.frame.distance
        s.run(0.1)
        check(s.frame.distance > from, "loop: the run home carries on while the player has the cat")
    }

    // Halving the speed doubles the time spent creeping.
    do {
        var slow = c
        slow.dashChance = 0
        slow.approachSpeed /= 2
        var b = Stage(slow)
        b.until(.sneaking)
        let from = b.history.count
        b.until(.near, within: 400)
        let moving = zip(b.history[from...], b.history[(from + 1)...]).filter { $1.distance < $0.distance }.count
        let expected = Int(((c.farDistance - c.nearDistance) / slow.approachSpeed * 60).rounded())
        check(abs(moving - expected) <= 2, "loop: half speed creeps twice as long, \(moving) vs \(expected)")
    }

    // Now and then a bold dash: a few steps at dashSpeed instead of the careful creep.
    do {
        var c = c
        c.dashChance = 0.5
        var s = Stage(c)
        s.until(.sneaking)
        let from = s.history.count
        s.until(.near)
        let speeds = zip(s.history[from...], s.history[(from + 1)...]).map { ($0.distance - $1.distance) * 60 }
        let creeping = speeds.filter { abs($0 - c.approachSpeed) < 0.01 }.count
        let dashing = speeds.filter { abs($0 - c.dashSpeed) < 0.01 }.count
        check(creeping > 0 && dashing > 0, "loop: creeps and dashes, \(creeping) and \(dashing) frames")
        check(speeds.allSatisfy { $0 < 0.01 || abs($0 - c.approachSpeed) < 0.01 || abs($0 - c.dashSpeed) < 0.01 || $0 < c.dashSpeed },
              "loop: only creep or dash speeds")
    }

    // Lingering keeps the game; absent sends the guest out, and a new match brings it back in.
    do {
        var s = Stage(c)
        s.until(.sneaking)
        s.presence = .lingering
        s.run(2)
        check(s.loop.phase == .sneaking, "loop: lingering doesn't interrupt")
        s.presence = .absent
        s.run(1.0 / 60)
        check(s.loop.phase == .leaving && s.frame.ask == nil, "loop: absent leaves and lets the cat be")
        let from = s.frame.distance
        s.run(0.5)
        check(s.frame.distance > from, "loop: walks out to the left")
        s.presence = .present
        s.run(1.0 / 60)
        check(s.loop.phase == .entering, "loop: a match while leaving re-enters")
        s.presence = .absent
        s.until(.hidden)
        check(!s.frame.visible, "loop: hidden once out")
    }

    // Room: a narrow perch moves the far point in; too narrow hides and pauses.
    do {
        var s = Stage(c)
        s.room = 50
        s.until(.waiting)
        check(abs(s.frame.distance - 50) < 0.01, "loop: far point clamped to the room")
        s.room = c.nearDistance - 1
        s.run(1)
        check(!s.frame.visible && s.frame.ask == nil && s.loop.phase == .waiting, "loop: no room hides and pauses")
        s.room = nil
        s.run(1)
        check(!s.frame.visible && s.loop.phase == .waiting, "loop: no perch hides and pauses")
        s.room = 400
        s.run(1.0 / 60)
        check(s.frame.visible, "loop: shows again with room")
    }

    // Reduce motion: static at the far point, the cat left alone, gone at once.
    do {
        var s = Stage(c)
        s.reduceMotion = true
        s.run(1.0 / 60)
        check(s.frame.visible && abs(s.frame.distance - c.farDistance) < 0.01 && s.frame.ask == nil,
              "loop: reduce motion appears at the far point")
        s.run(40)
        check(abs(s.frame.distance - c.farDistance) < 0.01, "loop: reduce motion never creeps")
        s.presence = .absent
        s.run(1.0 / 60)
        check(!s.frame.visible && s.frame.ask == nil, "loop: reduce motion leaves at once")
    }
}

// The crab stays inside its footprint on the perch line, to the left of the cat's box.
private func crabTests() {
    let width = 80, height = 40
    // Pixel (0, 0) is cat-local (-80, 44), y down.
    func render(walk: CGFloat = 0, blink: CGFloat = 0, bubbleAge: CGFloat = 0, bubblePop: CGFloat = 0)
        -> (Int, Int) -> (r: Int, g: Int, b: Int, a: Int) {
        let context = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: width * 4,
                                space: CGColorSpace(name: CGColorSpace.sRGB)!,
                                bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        context.translateBy(x: 0, y: CGFloat(height))
        context.scaleBy(x: 1, y: -1)
        context.translateBy(x: CGFloat(width), y: -44)
        CrabRenderer.draw(in: context, distance: 20, walk: walk, blink: blink, alpha: 1, bubbleAge: bubbleAge,
                          bubblePop: bubblePop)
        let bytes = Array(UnsafeBufferPointer(start: context.data!.assumingMemoryBound(to: UInt8.self),
                                              count: width * height * 4))
        return { x, y in
            let i = ((y - 44) * width + x + width) * 4
            return (Int(bytes[i]), Int(bytes[i + 1]), Int(bytes[i + 2]), Int(bytes[i + 3]))
        }
    }
    let footprint = CrabRenderer.footprint
    let top = CatGeometry.cornerY - Int(footprint.height)
    func spread(_ pixel: (Int, Int) -> (r: Int, g: Int, b: Int, a: Int)) -> (inside: Int, outside: Int, above: Int) {
        var outside = 0, inside = 0, above = 0
        for y in 44..<84 {
            for x in -80..<0 where pixel(x, y).a > 0 {
                let inColumns = CGFloat(x) >= -20 - footprint.width && CGFloat(x) < -20
                if inColumns && y >= top && y < CatGeometry.cornerY { inside += 1 } else { outside += 1 }
                if inColumns && y < top { above += 1 }
            }
        }
        return (inside, outside, above)
    }
    let plain = render()
    let still = spread(plain)
    check(still.outside == 0, "crab: nothing drawn outside the footprint, \(still.outside) pixels")
    check(still.inside > 150, "crab: fills its footprint, \(still.inside) pixels")
    // Terracotta Moon: the shell is #D68164.
    let shell = plain(-29, CatGeometry.cornerY - 6)
    check(shell.a == 255 && abs(shell.r - 0xD6) <= 3 && abs(shell.g - 0x81) <= 3 && abs(shell.b - 0x64) <= 3,
          "crab: terracotta shell, got \(shell)")

    // A held breath grows a bubble 2.5 times the reference size that rises over the crab's head. Bubble and burst
    // stay within 9 units above the footprint and 1 unit right of it.
    let bubble = render(bubbleAge: 2.5)
    var changed = 0
    for y in 44..<CatGeometry.cornerY { for x in -50 ..< -19 where bubble(x, y) != plain(x, y) { changed += 1 } }
    check(changed > 30, "crab: draws a big breath bubble, \(changed) pixels changed")
    let held = render(bubbleAge: 4.5)
    check(spread(held).above > 10, "crab: the held bubble rises over the crab's head, \(spread(held))")
    var stray = 0
    for age: CGFloat in [0.3, 2, 4.5, 9] {
        for pop: CGFloat in [0, 0.1, 0.3, 0.6, 0.9] {
            let pixel = render(bubbleAge: age, bubblePop: pop)
            for y in 44..<84 { for x in -80..<0 where pixel(x, y).a > 0 {
                if y < top - 9 || x >= -19 || x < -50 { stray += 1 }
            } }
        }
    }
    check(stray == 0, "crab: bubble and burst stay within 9 units above and 1 unit right, \(stray) stray pixels")

    // The burst happens where the bubble is: its skin and rim vanish, leaving rays all the way round.
    func box(_ pixel: (Int, Int) -> (r: Int, g: Int, b: Int, a: Int), _ base: (Int, Int) -> (r: Int, g: Int, b: Int, a: Int))
        -> (x: Int, y: Int, left: Int, right: Int, up: Int, down: Int) {
        var xs: [Int] = [], ys: [Int] = []
        for y in 44..<84 { for x in -80..<0 where pixel(x, y) != base(x, y) { xs.append(x); ys.append(y) } }
        let cx = (xs.min()! + xs.max()!) / 2, cy = (ys.min()! + ys.max()!) / 2
        return (cx, cy, xs.filter { $0 < cx - 3 }.count, xs.filter { $0 > cx + 3 }.count,
                ys.filter { $0 < cy - 3 }.count, ys.filter { $0 > cy + 3 }.count)
    }
    let ball = box(held, plain)
    let rays = render(bubbleAge: 4.5, bubblePop: 0.6)
    let burst = box(rays, plain)
    check(abs(burst.x - ball.x) <= 1 && abs(burst.y - ball.y) <= 1, "crab: bursts in place, \(ball) -> \(burst)")
    check(burst.left > 0 && burst.right > 0 && burst.up > 0 && burst.down > 0, "crab: rays all the way round, \(burst)")
    var rim = 0
    for x in (burst.x + 3)...(burst.x + 8) where rays(x, burst.y) != plain(x, burst.y) { rim += 1 }
    check(rim == 0, "crab: the burst leaves no rim, \(rim) pixels on its equator")

    // A blink squeezes the eyes shut: far less eye white shows.
    func eyeWhite(_ blink: CGFloat) -> Int {
        let ctx = CGContext(data: nil, width: 60, height: 30, bitsPerComponent: 8, bytesPerRow: 240,
                            space: CGColorSpace(name: CGColorSpace.sRGB)!,
                            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        ctx.scaleBy(x: 2, y: 2)
        ctx.translateBy(x: 30, y: -54)
        CrabRenderer.draw(in: ctx, distance: 0, walk: 0, blink: blink, alpha: 1)
        let px = ctx.data!.assumingMemoryBound(to: UInt8.self)
        return (0..<(60 * 30)).filter { px[$0 * 4] > 230 && px[$0 * 4 + 1] > 230 && px[$0 * 4 + 3] == 255 }.count
    }
    let open = eyeWhite(0), shut = eyeWhite(1)
    check(open > 10 && shut * 3 < open, "crab: blink closes the eyes, \(open) vs \(shut) white pixels")
}

// The crab blinks now and then, but never while the cat has its eyes on it.
private func blinkTests() {
    var blink = CrabBlink(random: SplitMix64(state: 5))
    let free = (0..<(60 * 30)).map { _ in blink.advance(dt: 1.0 / 60, watched: false) }
    check(free.contains { $0 > 0.9 }, "crab blink: blinks when unwatched")
    let watched = (0..<(60 * 30)).map { _ in blink.advance(dt: 1.0 / 60, watched: true) }
    check(watched.allSatisfy { $0 == 0 }, "crab blink: never blinks while watched")
}
