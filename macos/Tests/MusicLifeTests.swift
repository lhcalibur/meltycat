import CoreGraphics
import Foundation

// Next version, Step 3: music wakes the cat and keeps it out of deep sleep, so the crab can't visit while it plays.
func musicLifeTests(_ encounters: URL) {
    do {
        var p = MusicPresence()
        check(!p.update(now: 0, audible: false), "presence: silence is no music")
        check(p.update(now: 1, audible: true), "presence: a song starts")
        check(p.update(now: 4, audible: false), "presence: a 3-s gap between tracks keeps it")
        check(p.update(now: 4.1, audible: true), "presence: the next track")
        check(p.update(now: 9, audible: false), "presence: still held 4.9 s into a pause")
        check(!p.update(now: 10.2, audible: false), "presence: a 6-s pause ends it")
    }

    do {
        var d = Driver(seed: 31)
        _ = d.still(6.5 + 31)
        check(d.animation.deepAsleep, "music: deep asleep before the song")
        d.animation.hearMusic(true, now: d.time)
        let woke = d.still(1.5)
        check(!d.animation.asleep && !d.animation.deepAsleep && woke.last!.alert > 0.9,
              "music: a song wakes a deep sleeper")
        check(woke.allSatisfy { $0.hunt == 0 }, "music: but not into the hunt")

        let playing = d.still(600)
        check(!d.animation.deepAsleep && playing.contains { $0.alert == 0 },
              "music: through 10 minutes of a song the cat dozes but never sleeps deeply")
        check(playing.allSatisfy { $0.dreamCount == 0 }, "music: no Zs while it plays")

        d.animation.hearMusic(false, now: d.time)
        _ = d.still(29)
        check(!d.animation.deepAsleep, "music: once it stops, a full light sleep comes first")
        _ = d.still(2)
        check(d.animation.deepAsleep, "music: then deep sleep again")
    }

    do {
        var d = Driver(seed: 37)
        _ = d.still(15)
        check(d.animation.asleep && !d.animation.deepAsleep, "music: dozing before the song")
        d.animation.hearMusic(true, now: d.time)
        check(d.still(1.5).last!.alert > 0.9, "music: a song wakes a light sleeper too")
        d.animation.hearMusic(true, now: d.time)
        _ = d.still(10)
        d.animation.hearMusic(true, now: d.time)
        check(d.still(0.5).last!.alert == 0, "music: only the start wakes it, not every frame of the song")
    }

    do {
        var plain = Driver(seed: 41), off = Driver(seed: 41)
        var same = true
        for i in 0..<(240 * 60) {
            let at = CGPoint(x: 56 + (i / 600 % 3 == 0 ? CGFloat(i % 7) : 0), y: 53)
            off.animation.hearMusic(false, now: off.time + 1.0 / 60)
            if "\(plain.step(to: at))" != "\(off.step(to: at))" { same = false; break }
        }
        check(same, "music: with music off the cat lives exactly as in Step 2")
    }

    do {
        var d = Driver(seed: 43)
        _ = d.still(15)
        _ = d.jiggle(0.5)
        check(!d.animation.asleep && !d.animation.roused, "roused: ordinary input wakes a light sleeper, nothing more")
        _ = d.still(8)
        _ = d.shake(0.5)
        check(d.animation.roused, "roused: the player's hunt")
        _ = d.still(8)
        check(d.animation.asleep && !d.animation.roused, "roused: cleared once the cat sleeps again")
        d.animation.hearMusic(true, now: d.time)
        check(d.animation.roused, "roused: a song starting")
    }

    // The crab knows nothing of music: it goes when the cat is roused, whatever roused it.
    do {
        var gate = VisitGate()
        _ = gate.update(.present, deepAsleep: true, home: true, onStage: false, playerHunting: false)
        check(gate.update(.present, deepAsleep: false, home: false, onStage: true, playerHunting: false,
                          roused: true) == .absent && !gate.shooed && gate.woken,
              "gate: the cat is roused: the crab walks home, no freeze")
        check(gate.update(.present, deepAsleep: false, home: false, onStage: false, playerHunting: false,
                          roused: true) == .absent && !gate.woken, "gate: reported once")
        check(gate.update(.present, deepAsleep: true, home: true, onStage: false, playerHunting: false) == .present,
              "gate: back with the next deep sleep")
        check(gate.update(.present, deepAsleep: false, home: false, onStage: true, playerHunting: true,
                          roused: true) == .absent && gate.shooed && gate.woken,
              "gate: roused by the player's hunt, it freezes first")
    }

    guard let data = try? Data(contentsOf: encounters.appendingPathComponent("crab/crab.meltyencounter")),
          let scene = try? SneakSpec.parse(data) else {
        check(false, "music life: the crab file loads")
        return
    }

    // End to end as the app's frame wires it, with the AI at work throughout.
    do {
        let animation = Animation(random: SplitMix64(state: 29))
        var loop = GuestChoreography(scene.choreography, random: SplitMix64(state: 9))
        var gate = VisitGate()
        var time = 0.0
        var music = false
        let cursor = CGPoint(x: 56, y: 53)
        func tick(_ seconds: Double) -> [(pose: Pose, crab: Bool, phase: GuestChoreography.Phase)] {
            var out: [(Pose, Bool, GuestChoreography.Phase)] = []
            for _ in 0..<Int(seconds * 60) {
                time += 1.0 / 60
                animation.observe(now: time, cursor: cursor, inputTime: 0, scale: 1, overCat: false)
                animation.hearMusic(music, now: time)
                let home = loop.phase == .hidden || loop.phase == .leaving
                let onStage = !home && loop.phase != .frozen
                let presence = gate.update(.present, deepAsleep: animation.deepAsleep, home: home, onStage: onStage,
                                           playerHunting: animation.playerHunting, roused: animation.roused)
                if gate.shooed { loop.shoo() }
                let frame = loop.advance(dt: 1.0 / 60, presence: presence, catLooking: animation.catLooking,
                                         attentionOnGuest: animation.attentionOnGuest,
                                         bracedAtGuest: animation.bracedAtGuest, room: 300, reduceMotion: false)
                let target = CGPoint(x: -frame.distance - 15, y: 63)
                switch frame.ask {
                case .doze?: animation.dozeForGuest(peekingAt: nil)
                case .peek?: animation.dozeForGuest(peekingAt: target)
                case .attend(let level)?: animation.attendGuest(at: target, level: level)
                case nil: animation.releaseGuest()
                }
                let pose = animation.sample(now: time, cursor: cursor, tailDirection: 1, newPerch: time < 0.02)
                out.append((pose, frame.visible, loop.phase))
            }
            return out
        }
        check(tick(50).contains { $0.crab }, "music life: the crab comes to a deep sleeper")
        music = true
        let leaving = tick(20)
        check(leaving.contains { $0.pose.alert > 0.9 }, "music life: the song wakes the cat")
        check(!leaving.contains { $0.phase == .frozen }, "music life: the crab isn't shooed, it just goes")
        check(leaving.last.map { !$0.crab } ?? false, "music life: and is home within 20 s")
        let song = tick(180)
        check(song.allSatisfy { !$0.crab }, "music life: no crab through a 3-minute song")
        music = false
        let after = tick(29)
        check(after.allSatisfy { !$0.crab }, "music life: none in the first light sleep after it")
        check(tick(30).contains { $0.crab }, "music life: it comes back once the cat sleeps deeply")
    }
}
