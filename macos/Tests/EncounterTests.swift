import CoreGraphics
import Foundation

// The shared signal replays, the Crab Scene fixture, and the approach-retreat loop (encounters/CONTRACT.md).
func encounterTests(_ encounters: URL) {
    let sceneData = try? Data(contentsOf: encounters.appendingPathComponent("crab.scene.json"))
    guard let sceneData, let scene = try? Scene.parse(sceneData) else {
        check(false, "encounters: crab.scene.json parses")
        return
    }
    check(scene.look == "crab" && scene.trigger.lingerSeconds == 4, "encounters: fixture trigger and look")
    check(scene.choreography.waitSeconds == 6...14 && scene.choreography.nearDistance < scene.choreography.farDistance,
          "encounters: fixture choreography")
    check(scene.choreography.noticeDistance > scene.choreography.nearDistance
          && scene.choreography.noticeDistance < scene.choreography.farDistance, "encounters: noticeDistance between")
    check((try? Scene.parse(Data("{\"format\":\"meltycat-scene\",\"formatVersion\":2}".utf8))) == nil,
          "encounters: a newer Scene format is refused")

    replayTests(encounters.appendingPathComponent("replays"), scene: scene)
    crabTests()
    choreographyTests(scene.choreography)
}

private func replayTests(_ directory: URL, scene: Scene) {
    let files = (try? FileManager.default.contentsOfDirectory(at: directory, includingPropertiesForKeys: nil))?
        .filter { $0.pathExtension == "json" }.sorted { $0.lastPathComponent < $1.lastPathComponent } ?? []
    check(files.count >= 10, "replays: found \(files.count)")
    let stamp = ISO8601DateFormatter()
    for url in files {
        let name = url.lastPathComponent
        guard let data = try? Data(contentsOf: url),
              let replay = try? JSONSerialization.jsonObject(with: data) as? [String: Any],
              let start = (replay["start"] as? String).flatMap(stamp.date(from:))?.timeIntervalSince1970,
              let linger = replay["lingerSeconds"] as? Double,
              let steps = replay["steps"] as? [[String: Any]] else {
            check(false, "replay \(name) loads")
            continue
        }
        check(linger == scene.trigger.lingerSeconds, "replay \(name) uses the fixture linger")
        var files: [String: (data: Data, modified: TimeInterval)] = [:]
        var trigger = EncounterTrigger(scene.trigger)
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
                trigger = EncounterTrigger(scene.trigger)
            }
            let entries = files.map { file in
                SignalReader.Entry(name: file.key, modified: file.value.modified, size: file.value.data.count) {
                    file.value.data
                }
            }
            let signals = SignalReader.pass(entries, now: now)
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

private struct Stage {
    var loop: GuestChoreography
    var attention = true
    var braced = false
    var room: CGFloat? = 400
    var reduceMotion = false
    var presence = EncounterTrigger.Presence.present
    var frame = GuestChoreography.Frame(visible: false, distance: 0, attend: nil)

    init(_ choreography: Scene.Choreography, seed: UInt64 = 3) {
        loop = GuestChoreography(choreography, random: SplitMix64(state: seed))
    }

    @discardableResult
    mutating func run(_ seconds: Double, until done: ((GuestChoreography) -> Bool)? = nil) -> Double {
        var elapsed = 0.0
        while elapsed < seconds - 1e-9 {
            if let done, done(loop) { break }
            frame = loop.advance(dt: 1.0 / 60, presence: presence, attentionOnGuest: attention,
                                 bracedAtGuest: braced, room: room, reduceMotion: reduceMotion)
            elapsed += 1.0 / 60
        }
        return elapsed
    }

    mutating func untilNoticed() {
        var guard_ = 0
        while frame.distance > loop.choreography.noticeDistance || !frame.visible, guard_ < 6000 {
            run(1.0 / 60)
            guard_ += 1
        }
    }

    @discardableResult
    mutating func until(_ phase: GuestChoreography.Phase, within seconds: Double = 60) -> Double {
        run(seconds) { $0.phase == phase }
    }
}

private func choreographyTests(_ c: Scene.Choreography) {
    // Absent: nothing to show, nothing requested.
    do {
        var s = Stage(c)
        s.presence = .absent
        s.run(1)
        check(!s.frame.visible && s.frame.attend == nil && s.loop.phase == .hidden, "loop: absent stays hidden")
    }

    // The full loop: walk in, wait a drawn time, approach, hold until the cat braces, retreat, settle, wait.
    do {
        var s = Stage(c)
        s.run(1.0 / 60)
        check(s.loop.phase == .entering && s.frame.visible && s.frame.attend == nil, "loop: the cat ignores the entrance")
        check(s.frame.distance > c.farDistance, "loop: walks in from beyond the far point")
        s.until(.waiting)
        check(abs(s.frame.distance - c.farDistance) < 0.01 && s.frame.attend == nil,
              "loop: waits at the far point, unnoticed, \(s.frame.distance)")
        let waited = s.until(.approaching)
        check(waited >= 6 - 0.02 && waited <= 14 + 0.02, "loop: wait drawn from waitSeconds, \(waited)")
        s.attention = false
        s.run(1)
        check(abs(s.frame.distance - (c.farDistance - c.approachSpeed)) < 0.5 && s.frame.attend == nil,
              "loop: approaches unnoticed at approachSpeed whatever the cat does, \(s.frame.distance)")
        s.attention = true
        s.untilNoticed()
        check(s.frame.attend == 1, "loop: past noticeDistance the cat goes to level 1")
        s.until(.near)
        check(abs(s.frame.distance - c.nearDistance) < 0.01 && s.frame.attend == 2, "loop: near asks for level 2")
        s.run(30)
        check(s.loop.phase == .near, "loop: no timeout, the guest waits for the brace")
        s.braced = true
        let held = s.until(.retreating)
        check(abs(held - c.reactSeconds) < 0.05, "loop: holds reactSeconds once braced, \(held)")
        s.braced = false
        s.run(1.0 / 60)
        check(s.frame.attend == 2, "loop: the cat stays braced while the guest runs home")
        let half = Double((c.farDistance - c.nearDistance) / c.retreatSpeed) / 2
        s.run(half)
        // Runs whole frames, so allow one frame's travel.
        check(abs(s.frame.distance - (c.nearDistance + c.retreatSpeed * CGFloat(half + 1.0 / 60))) <= c.retreatSpeed / 60 + 0.1,
              "loop: retreats at retreatSpeed, \(s.frame.distance)")
        s.until(.settling)
        check(abs(s.frame.distance - c.farDistance) < 0.01 && s.frame.attend == nil,
              "loop: settles at the far point and the cat relaxes")
        let settled = s.until(.waiting)
        check(abs(settled - c.settleSeconds) < 0.05, "loop: settles settleSeconds, \(settled)")
    }

    // Halving the approach speed doubles the approach.
    do {
        var slow = c
        slow.approachSpeed /= 2
        var a = Stage(c), b = Stage(slow)
        a.until(.approaching)
        b.until(.approaching)
        let fast = a.until(.near), halved = b.until(.near)
        check(abs(halved - 2 * fast) < 0.05, "loop: half speed takes twice as long, \(fast) vs \(halved)")
    }

    // Attention taken: the approach holds and resumes resumeSeconds after the cat looks back; near withdraws
    // level 2; the retreat carries on.
    do {
        var s = Stage(c)
        s.until(.approaching)
        s.untilNoticed()
        s.run(0.5)
        s.attention = false
        let held = s.frame.distance
        s.run(3)
        check(abs(s.frame.distance - held) < 0.01 && s.loop.phase == .approaching, "loop: approach holds")
        s.attention = true
        s.run(c.resumeSeconds - 0.1)
        check(abs(s.frame.distance - held) < 0.01, "loop: waits resumeSeconds before moving")
        s.run(0.5)
        check(s.frame.distance < held - 1, "loop: approach resumes")

        s.until(.near)
        s.attention = false
        s.run(1)
        check(s.frame.attend == 1, "loop: near withdraws level 2 while the cat is away")
        s.braced = true
        s.run(2)
        check(s.loop.phase == .near, "loop: a brace while away doesn't count")
        s.attention = true
        s.braced = false
        s.run(c.resumeSeconds + 0.1)
        check(s.frame.attend == 2, "loop: near asks for level 2 again")
        s.braced = true
        s.until(.retreating)
        s.braced = false
        s.attention = false
        let from = s.frame.distance
        s.run(1)
        check(s.frame.distance > from + 10, "loop: the retreat carries on while the cat is away")
    }

    // Lingering keeps the loop; absent sends the guest out, and a new match brings it back in.
    do {
        var s = Stage(c)
        s.until(.approaching)
        s.presence = .lingering
        s.run(2)
        check(s.loop.phase == .approaching, "loop: lingering doesn't interrupt")
        s.presence = .absent
        s.run(1.0 / 60)
        check(s.loop.phase == .leaving && s.frame.attend == nil, "loop: absent leaves and releases the cat")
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
        check(!s.frame.visible && s.frame.attend == nil && s.loop.phase == .waiting, "loop: no room hides and pauses")
        s.room = nil
        s.run(1)
        check(!s.frame.visible && s.loop.phase == .waiting, "loop: no perch hides and pauses")
        s.room = 400
        s.run(1.0 / 60)
        check(s.frame.visible, "loop: shows again with room")
    }

    // Reduce motion: static at the far point, no approach, leaves at once.
    do {
        var s = Stage(c)
        s.reduceMotion = true
        s.run(1.0 / 60)
        check(s.frame.visible && abs(s.frame.distance - c.farDistance) < 0.01 && s.frame.attend == nil,
              "loop: reduce motion appears at the far point")
        s.run(40)
        check(abs(s.frame.distance - c.farDistance) < 0.01, "loop: reduce motion never approaches")
        s.presence = .absent
        s.run(1.0 / 60)
        check(!s.frame.visible && s.frame.attend == nil, "loop: reduce motion leaves at once")
    }
}

// The crab stays inside its footprint on the perch line, to the left of the cat's box.
private func crabTests() {
    let width = 80, height = 40
    let context = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: width * 4,
                            space: CGColorSpace(name: CGColorSpace.sRGB)!,
                            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    // Pixel (0, 0) is cat-local (-80, 44), y down.
    context.translateBy(x: 0, y: CGFloat(height))
    context.scaleBy(x: 1, y: -1)
    context.translateBy(x: CGFloat(width), y: -44)
    CrabRenderer.draw(in: context, distance: 20, walk: 0, blink: 0, alpha: 1)
    let bytes = context.data!.assumingMemoryBound(to: UInt8.self)
    let alpha = { (x: Int, y: Int) -> Int in
        let px = x + width, py = y - 44
        return Int(bytes[(py * width + px) * 4 + 3])
    }
    let footprint = CrabRenderer.footprint
    var outside = 0, inside = 0
    for y in 44..<84 {
        for x in -80..<0 {
            let inFootprint = CGFloat(x) >= -20 - footprint.width && CGFloat(x) < -20
                && CGFloat(y) >= CGFloat(CatGeometry.cornerY) - footprint.height && y < CatGeometry.cornerY
            if alpha(x, y) > 0 { if inFootprint { inside += 1 } else { outside += 1 } }
        }
    }
    check(outside == 0, "crab: nothing drawn outside the footprint, \(outside) pixels")
    check(inside > 150, "crab: fills its footprint, \(inside) pixels")
    check(alpha(-35, CatGeometry.cornerY - 8) == 255, "crab: solid body")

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
