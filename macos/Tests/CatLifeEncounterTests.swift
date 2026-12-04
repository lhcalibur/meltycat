import CoreGraphics
import Foundation

// Next version, Step 2: the crab only comes to a deeply sleeping cat, and a shake sends it home for good.
func catLifeEncounterTests(_ encounters: URL) {
    guard let data = try? Data(contentsOf: encounters.appendingPathComponent("crab/crab.meltyencounter")),
          let scene = try? SneakSpec.parse(data) else {
        check(false, "cat life: the crab file loads")
        return
    }

    // The gate between what calls the crab and its choreography.
    do {
        var gate = VisitGate()
        check(gate.update(.present, deepAsleep: false, home: true, onStage: false, playerHunting: false) == .absent,
              "gate: AI at work but the cat is awake: no crab")
        check(gate.update(.present, deepAsleep: false, home: true, onStage: false, playerHunting: false) == .absent,
              "gate: nor while it only dozes")
        check(gate.update(.present, deepAsleep: true, home: true, onStage: false, playerHunting: false) == .present,
              "gate: the cat sleeps deeply: the crab comes")
        check(gate.update(.present, deepAsleep: false, home: false, onStage: true, playerHunting: false) == .present,
              "gate: it stays while the AI works, even once the cat sleeps lightly")
        check(gate.update(.lingering, deepAsleep: false, home: false, onStage: true, playerHunting: false) == .lingering,
              "gate: and through the signal's linger")
        check(gate.update(.absent, deepAsleep: true, home: false, onStage: true, playerHunting: false) == .absent,
              "gate: the AI is done: the crab goes")
        check(gate.update(.present, deepAsleep: false, home: false, onStage: false, playerHunting: false) == .absent,
              "gate: called back while leaving, it needs a deep sleeper again")
        _ = gate.update(.present, deepAsleep: true, home: true, onStage: false, playerHunting: false)
        check(gate.shooed == false, "gate: nothing shooed yet")
        check(gate.update(.present, deepAsleep: false, home: false, onStage: true, playerHunting: true) == .absent
              && gate.shooed, "gate: a shake sends the crab home")
        check(gate.update(.present, deepAsleep: false, home: false, onStage: false, playerHunting: false) == .absent
              && !gate.shooed, "gate: the shoo is reported once")
        check(gate.update(.present, deepAsleep: false, home: true, onStage: false, playerHunting: false) == .absent,
              "gate: with the AI still at work it waits for a new deep sleep")
        check(gate.update(.present, deepAsleep: true, home: true, onStage: false, playerHunting: false) == .present,
              "gate: and comes back with it")
        var still = VisitGate()
        _ = still.update(.present, deepAsleep: true, home: true, onStage: false, playerHunting: false)
        check(still.update(.present, deepAsleep: true, home: false, onStage: false, playerHunting: true) == .present
              && !still.shooed, "gate: a shake before the crab is on stage doesn't count")
    }

    // Shooed, the crab freezes where it is, asks nothing of the cat, then walks home.
    do {
        var c = scene.choreography
        c.dashChance = 0
        var loop = GuestChoreography(c, random: SplitMix64(state: 5))
        var frame = loop.advance(dt: 0, presence: .present, catLooking: false, attentionOnGuest: false,
                                 bracedAtGuest: false, room: 400, reduceMotion: false)
        for _ in 0..<(20 * 60) where loop.phase != .sneaking {
            frame = loop.advance(dt: 1.0 / 60, presence: .present, catLooking: false, attentionOnGuest: false,
                                 bracedAtGuest: false, room: 400, reduceMotion: false)
        }
        for _ in 0..<(3 * 60) {
            frame = loop.advance(dt: 1.0 / 60, presence: .present, catLooking: false, attentionOnGuest: false,
                                 bracedAtGuest: false, room: 400, reduceMotion: false)
        }
        let at = frame.distance
        loop.shoo()
        var frozen: [GuestChoreography.Frame] = []
        for _ in 0..<Int(GuestChoreography.freezeSeconds * 60) - 1 {
            frozen.append(loop.advance(dt: 1.0 / 60, presence: .absent, catLooking: true, attentionOnGuest: false,
                                       bracedAtGuest: false, room: 400, reduceMotion: false))
        }
        check(frozen.allSatisfy { $0.visible && $0.distance == at && $0.ask == nil },
              "shoo: the crab freezes in place and lets the cat go")
        var left = false
        for _ in 0..<(30 * 60) {
            frame = loop.advance(dt: 1.0 / 60, presence: .absent, catLooking: true, attentionOnGuest: false,
                                 bracedAtGuest: false, room: 400, reduceMotion: false)
            if !frame.visible { left = true; break }
            check(frame.ask == nil, "shoo: no doze is asked on the way out")
        }
        check(left && loop.phase == .hidden, "shoo: then it walks home")
    }

    // The idle roll waits for deep sleep; a shake ends the visit and its remaining rounds.
    do {
        let rule = SneakSpec.Idle(asleepSeconds: 10, chance: 1, rounds: 2...2, cooldownSeconds: 180...180)
        var t = IdleTrigger(rule, firstVisitCertain: false, dice: RandomDice(SplitMix64(state: 1)))
        var p = EncounterTrigger.Presence.absent
        for _ in 0..<600 {
            p = t.update(dt: 0.1, asleep: true, deep: false, signal: .absent, guestOut: true, fits: true,
                         reduceMotion: false, paused: false)
        }
        check(p == .absent && t.roundsLeft == 0, "idle: 60 s of light sleep, no roll")
        p = t.update(dt: 0.1, asleep: true, deep: true, signal: .absent, guestOut: true, fits: true,
                     reduceMotion: false, paused: false)
        check(p == .present && t.roundsLeft == 2, "idle: deep sleep rolls")
        t.shooed()
        check(t.roundsLeft == 0, "idle: a shake ends the visit's rounds")
    }

    // End to end, wired as the app's frame does (observe, crab, ask, sample), with the AI at work throughout.
    do {
        let animation = Animation(random: SplitMix64(state: 29))
        var loop = GuestChoreography(scene.choreography, random: SplitMix64(state: 9))
        var gate = VisitGate()
        var time = 0.0, lastInput = 0.0
        var cursor = CGPoint(x: 56, y: 53)
        func tick(_ seconds: Double, shaking: Bool = false) -> [(pose: Pose, crab: Bool, phase: GuestChoreography.Phase)] {
            var out: [(Pose, Bool, GuestChoreography.Phase)] = []
            for i in 0..<Int(seconds * 60) {
                time += 1.0 / 60
                if shaking {
                    cursor = CGPoint(x: 56 + (i % 2 == 0 ? -25 : 25), y: 53)
                    lastInput = time
                }
                animation.observe(now: time, cursor: cursor, inputTime: lastInput, scale: 1, overCat: false)
                let home = loop.phase == .hidden || loop.phase == .leaving
                let presence = gate.update(.present, deepAsleep: animation.deepAsleep, home: home,
                                           onStage: !home && loop.phase != .frozen, playerHunting: animation.playerHunting)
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
        let light = tick(44)
        check(light.allSatisfy { !$0.crab }, "life: the AI works but the cat only dozes: no crab yet")
        let deep = tick(20)
        check(deep.contains { $0.crab }, "life: the cat sleeps deeply: the crab comes")
        check(deep.suffix(60).allSatisfy { $0.pose.alert == 0 }, "life: and the cat plays asleep")
        let shaken = tick(1.2, shaking: true)
        check(shaken.contains { $0.phase == .frozen }, "life: a shake freezes the crab")
        check(shaken.last!.pose.alert > 0.9 && shaken.last!.pose.hunt > 0.5, "life: the cat wakes into the hunt")
        let after = tick(4)
        check(after.allSatisfy { $0.pose.alert > 0.9 }, "life: no forced doze afterwards: the cat stays awake")
        check(after.last.map { !$0.crab } ?? false, "life: the crab has gone home")
        let waiting = tick(40)
        check(waiting.allSatisfy { !$0.crab }, "life: with the AI still at work it waits for the next deep sleep")
        let back = tick(25)
        check(back.contains { $0.crab }, "life: and comes back once the cat sleeps deeply again")
    }

    // The cat side: the player's hunt is visible to the crab.
    do {
        var d = Driver(seed: 23)
        _ = d.jiggle(0.5)
        check(!d.animation.playerHunting, "player: no hunt while jiggling")
        _ = d.shake(0.3)
        check(d.animation.playerHunting, "player: a shake is a hunt")
    }
}
