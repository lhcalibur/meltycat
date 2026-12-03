import CoreGraphics
import Foundation

// The idle trigger: a guest may come while the cat sleeps by real idle, no signal needed.
func idleTests(_ choreography: SneakSpec.Choreography) {
    let rule = SneakSpec.Idle(asleepSeconds: 10, chance: 0.5, rounds: 1...2, cooldownSeconds: 180...300)

    // The trigger: signal and idle are each optional, but one is required.
    do {
        func scene(_ trigger: String) -> SneakSpec? {
            let json = """
            {"format":"meltycat-encounter","formatVersion":1,"id":"crab","name":"Crab","version":"1","author":"MeltyCat",
             "assets":[{"id":"crab","look":"crab"}],"trigger":\(trigger),
             "choreography":{"style":"back-and-forth","pattern":"sneak","farDistance":180,"nearDistance":-11,"waitSeconds":[0.2,0.8],
              "approachSpeed":12,"stepSeconds":[0.5,1.2],"pauseSeconds":[0.3,1.0],"dashChance":0.25,"dashSpeed":36,
              "dashSeconds":[0.4,0.8],"peekEverySeconds":[3,8],"peekSeconds":[2,10],"stareSeconds":1.2,
              "reactSeconds":0.1,"retreatSpeed":165,"settleSeconds":4.5,"resumeSeconds":2.0}}
            """
            return try? SneakSpec.parse(Data(json.utf8))
        }
        let idle = "\"idle\":{\"asleepSeconds\":10,\"chance\":0.5,\"rounds\":[1,2],\"cooldownSeconds\":[180,300]}"
        let signal = "\"signal\":{\"sources\":[\"claude-code\"],\"states\":[\"working\"]}"
        let both = scene("{\(signal),\(idle),\"lingerSeconds\":4}")
        check(both?.trigger.idle == rule && both?.trigger.sources == ["claude-code"], "idle: the crab file reads both triggers")
        let idleOnly = scene("{\(idle),\"lingerSeconds\":4}")
        check(idleOnly?.trigger.idle == rule && idleOnly?.trigger.sources.isEmpty == true, "idle: idle alone is enough")
        check(scene("{\(signal),\"lingerSeconds\":4}")?.trigger.idle == nil, "idle: signal alone has no idle")
        check(scene("{\"lingerSeconds\":4}") == nil, "idle: a state trigger needs at least one source")
        check(scene("{\"idle\":{\"asleepSeconds\":10,\"chance\":1.5,\"rounds\":[1,2],\"cooldownSeconds\":[180,300]},"
                    + "\"lingerSeconds\":4}") == nil, "idle: chance above 1 is refused")
        check(scene("{\"idle\":{\"asleepSeconds\":10,\"chance\":0.5,\"rounds\":[0,2],\"cooldownSeconds\":[180,300]},"
                    + "\"lingerSeconds\":4}") == nil, "idle: at least one round")
    }

    func trigger(_ rule: SneakSpec.Idle, certain: Bool = false, seed: UInt64 = 5) -> IdleTrigger {
        IdleTrigger(rule, firstVisitCertain: certain, dice: RandomDice(SplitMix64(state: seed)))
    }
    let dt = 1.0 / 60
    func run(_ t: inout IdleTrigger, _ seconds: Double, asleep: Bool = true, signal: EncounterTrigger.Presence = .absent,
             guestOut: Bool = true, fits: Bool = true, reduceMotion: Bool = false) -> EncounterTrigger.Presence {
        var presence = EncounterTrigger.Presence.absent
        for _ in 0..<Int((seconds * 60).rounded()) {
            presence = t.update(dt: dt, asleep: asleep, signal: signal, guestOut: guestOut, fits: fits,
                                reduceMotion: reduceMotion, paused: false)
        }
        return presence
    }
    var sure = rule
    sure.chance = 1
    var never = rule
    never.chance = 0

    // Rolls only after 10 s of real sleep; waking restarts the count.
    do {
        var t = trigger(sure)
        check(run(&t, 9.9) == .absent, "idle: no roll before 10 s asleep")
        check(run(&t, 0.2, asleep: false) == .absent, "idle: awake")
        check(run(&t, 9.9) == .absent, "idle: waking restarts the count")
        check(run(&t, 0.2) == .present && rule.rounds.contains(t.roundsLeft), "idle: a hit after 10 s, \(t.roundsLeft)")
    }

    // A miss waits for the next sleep, and does not cool down.
    do {
        var t = trigger(never)
        check(run(&t, 60) == .absent, "idle: a miss")
        t.rule.chance = 1
        check(run(&t, 60) == .absent, "idle: one roll per sleep")
        _ = run(&t, 1, asleep: false)
        check(run(&t, 10.1) == .present, "idle: the next sleep rolls again, with no cooldown")
    }

    // The first roll after switching on always hits, and only the first.
    do {
        var t = trigger(never, certain: true)
        check(run(&t, 10.1) == .present, "idle: first visit is certain")
        while t.roundsLeft > 0 { t.roundEnded() }
        t.left()
        _ = run(&t, 301, asleep: false)
        check(run(&t, 10.1) == .absent, "idle: afterwards the chance applies")
    }

    // The certain visit waits, untouched, while it can't start.
    do {
        var t = trigger(never, certain: true)
        check(run(&t, 20, fits: false) == .absent, "idle: no roll without room")
        check(run(&t, 20, reduceMotion: true) == .absent, "idle: no roll with reduce motion")
        check(run(&t, 20, signal: .present, guestOut: false) == .present, "idle: a signal visit passes through")
        check(run(&t, 3, signal: .lingering, guestOut: false) == .lingering, "idle: lingering passes through")
        check(run(&t, 1, guestOut: false) == .absent, "idle: no roll while the guest is still leaving")
        check(t.roundsLeft == 0, "idle: nothing rolled meanwhile")
        t.left()
        check(run(&t, 179) == .absent, "idle: a signal visit's exit cools down too")
        check(run(&t, 122) == .present, "idle: the certain visit after the cooldown")
    }

    // Rounds count down as the choreography finishes them; then the guest leaves and the cooldown starts.
    do {
        var t = trigger(sure, seed: 9)
        _ = run(&t, 10.1)
        let rounds = t.roundsLeft
        for _ in 0..<rounds {
            check(run(&t, 1, guestOut: false) == .present, "idle: present while rounds remain")
            t.roundEnded()
        }
        check(run(&t, 1, guestOut: false) == .absent, "idle: absent once the rounds are done")
        t.left()
        check(run(&t, 179) == .absent, "idle: no roll in the cooldown, though the cat sleeps on")
        check(run(&t, 122) == .present, "idle: still asleep after the cooldown, so it rolls at once")
    }

    // Natural waking ends the visit after the current round, for good.
    do {
        var t = trigger(sure)
        while t.roundsLeft < 2 {
            t = trigger(sure, seed: UInt64.random(in: 0...1000))
            _ = run(&t, 10.1)
        }
        _ = run(&t, 0.1, asleep: false, guestOut: false)
        check(t.roundsLeft == 1, "idle: waking leaves only the current round")
        _ = run(&t, 20, guestOut: false)
        check(t.roundsLeft == 1, "idle: falling asleep again doesn't bring rounds back")
        t.roundEnded()
        check(run(&t, 0.1, guestOut: false) == .absent, "idle: leaves after that round")
    }

    // A signal arriving mid-visit keeps the guest; when the rounds run out the signal holds it.
    do {
        var t = trigger(sure)
        _ = run(&t, 10.1)
        let rounds = t.roundsLeft
        check(run(&t, 1, signal: .present, guestOut: false) == .present, "idle: signal during a visit")
        for _ in 0..<rounds { t.roundEnded() }
        check(run(&t, 1, signal: .present, guestOut: false) == .present, "idle: the signal carries on")
        check(run(&t, 1, signal: .lingering, guestOut: false) == .lingering, "idle: then lingers")
    }

    // Reduce motion turned on mid-visit: a still guest finishes no rounds, so it goes.
    do {
        var t = trigger(sure)
        _ = run(&t, 10.1)
        check(run(&t, dt, guestOut: false, reduceMotion: true) == .absent && t.roundsLeft == 0,
              "idle: reduce motion ends an idle visit")
    }

    // A pause holds everything, rolls included.
    do {
        var t = trigger(sure)
        _ = run(&t, 9.9)
        for _ in 0..<600 { _ = t.update(dt: 0, asleep: true, signal: .absent, guestOut: true, fits: true,
                                        reduceMotion: false, paused: true) }
        check(t.roundsLeft == 0, "idle: no roll while paused")
        check(run(&t, 0.2) == .present, "idle: the sleep count carries on after the pause")
    }

    // The choreography counts finished rounds: home, watched, and back to waiting.
    do {
        var c = choreography
        c.dashChance = 0
        var loop = GuestChoreography(c, random: SplitMix64(state: 3))
        var ask: GuestChoreography.Ask?
        var rounds: [Int] = []
        for _ in 0..<(300 * 60) {
            let attend: Bool
            if case .attend? = ask { attend = true } else { attend = false }
            ask = loop.advance(dt: dt, presence: .present, catLooking: ask != .doze, attentionOnGuest: attend,
                               bracedAtGuest: attend, room: 400, reduceMotion: false).ask
            if rounds.last != loop.rounds { rounds.append(loop.rounds) }
        }
        check(rounds.first == 0 && rounds.count >= 3 && rounds == Array(0..<rounds.count),
              "idle: rounds count up one at a time, \(rounds)")
    }

    // The cat's real sleep, apart from any guest: only waking for real counts.
    do {
        var d = Driver(seed: 31)
        _ = d.jiggle(1)
        check(!d.animation.asleep, "asleep: awake after real input")
        _ = d.still(6.2)
        check(d.animation.asleep, "asleep: after 6 s idle")
        _ = d.step(to: CGPoint(x: d.cursor.x + 1, y: d.cursor.y))
        _ = d.still(0.5)
        check(d.animation.asleep, "asleep: a nudge of the mouse doesn't wake it")
        _ = d.jiggle(1)
        check(!d.animation.asleep, "asleep: real movement wakes it")
        d.animation.dozeForGuest(peekingAt: nil)
        _ = d.still(1)
        check(!d.animation.asleep, "asleep: a guest's doze is not real sleep")
    }
}

// What the Encounters window shows: which tool brought the guest, and when a tool was last heard from.
func encounterStatusTests() {
    let trigger = SneakSpec.Trigger(sources: ["claude-code", "codex"], states: ["working", "waiting"], lingerSeconds: 4)
    var t = EncounterTrigger(trigger)
    let working = Signal(file: "codex.a.json", source: "codex", state: "working")
    let idle = Signal(file: "claude-code.b.json", source: "claude-code", state: "idle")
    _ = t.update([idle], now: 0)
    check(t.source == nil, "status: a signal that doesn't match brings no one")
    _ = t.update([idle, working], now: 1)
    check(t.source == "codex", "status: the matching tool is named")
    _ = t.update([], now: 2)
    check(t.presence == .lingering && t.source == "codex", "status: still named while lingering")
    _ = t.update([], now: 7)
    check(t.presence == .absent && t.source == nil, "status: forgotten once absent")

    var heard = HeardSignals(trigger)
    check(heard.last == nil, "status: nothing heard yet")
    heard.note([idle], at: 100)
    check(heard.last == HeardSignals.Last(source: "claude-code", at: 100), "status: any valid signal counts as heard")
    heard.note([], at: 160)
    check(heard.last?.at == 100, "status: silence keeps the last time")
    heard.note([idle, working], at: 200)
    check(heard.last == HeardSignals.Last(source: "codex", at: 200), "status: a matching signal is named first")
}

func encounterStatusLineTests() {
    let text = Language(setting: "en")!.encountersText
    func lines(_ enabled: Bool, _ visit: EncounterRuntime.Visit, _ heard: HeardSignals.Last?) -> [String] {
        EncounterRuntime.statusLines(text, enabled: enabled, visit: visit, heard: heard, now: 1000)
    }
    check(lines(false, .none, nil) == ["Off"], "status line: off says only off")
    check(lines(true, .none, nil) == ["On: the crab may come once the cat falls asleep", "No signal from Claude Code or Codex yet"], "status line: on, nothing heard")
    check(lines(true, .asleep, nil)[0] == "The cat is asleep, and the crab is here", "status line: came because the cat sleeps")
    check(lines(true, .signal("claude-code"), .init(source: "claude-code", at: 990))
          == ["The crab came with Claude Code", "Last signal from Claude Code: just now"], "status line: came with a tool")
    check(lines(true, .none, .init(source: "codex", at: 1000 - 185))[1] == "Last signal from Codex: 3 min ago",
          "status line: minutes since the last signal")
    check(lines(true, .none, .init(source: "my-tool", at: 1000))[1] == "Last signal from my-tool: just now",
          "status line: an unknown tool keeps its id")
    for language in Language.all {
        let t = language.encountersText
        check(t.cameWithFormat.contains("{tool}") && t.heardFormat.contains("{tool}") && t.heardFormat.contains("{when}")
              && t.minutesAgoFormat.contains("{n}") && t.menuTitle.hasSuffix("…"), "status line: \(language.setting) placeholders")
        check(!t.copyGuide.isEmpty && !t.copied.isEmpty, "copy guide: \(language.setting) text")
    }
    let en = Language(setting: "en")!.encountersText, zh = Language(setting: "zh-CN")!.encountersText
    check((en.copyGuide, en.copied, zh.copyGuide, zh.copied) == ("Copy Install Guide", "Copied", "复制安装指南", "已复制"),
          "copy guide: the contract's English and Chinese")
}

// Rolls and cooldowns taken in order from a replay (CONTRACT 2.6).
private struct ScriptedDice: IdleDice {
    var rolls: [(hit: Bool, rounds: Int)]
    var cooldowns: [Double]
    var pendingRounds = 0
    var ranOut = false

    mutating func hit(_ chance: Double) -> Bool {
        guard !rolls.isEmpty else { ranOut = true; return false }
        let roll = rolls.removeFirst()
        pendingRounds = roll.rounds
        return roll.hit
    }

    mutating func rounds(_ range: ClosedRange<Int>) -> Int { pendingRounds }

    mutating func cooldown(_ range: ClosedRange<Double>) -> Double {
        guard !cooldowns.isEmpty else { ranOut = true; return 0 }
        return cooldowns.removeFirst()
    }
}

func idleReplayTests(_ directory: URL) {
    let files = (try? FileManager.default.contentsOfDirectory(at: directory, includingPropertiesForKeys: nil))?
        .filter { $0.pathExtension == "json" }.sorted { $0.lastPathComponent < $1.lastPathComponent } ?? []
    check(files.count >= 4, "idle replays: found \(files.count)")
    for url in files {
        let name = url.lastPathComponent
        guard let data = try? Data(contentsOf: url),
              let replay = try? JSONSerialization.jsonObject(with: data) as? [String: Any],
              replay["format"] as? String == "meltycat-idle-replay",
              let config = (replay["trigger"] as? [String: Any])?["idle"] as? [String: Any],
              let rule = try? SneakSpec.Idle.parse(config),
              let rolls = replay["rolls"] as? [[String: Any]], let cooldowns = replay["cooldowns"] as? [Double],
              let steps = replay["steps"] as? [[String: Any]] else {
            check(false, "idle replay \(name) loads")
            continue
        }
        let dice = ScriptedDice(rolls: rolls.map { ($0["hit"] as? Bool ?? false, $0["rounds"] as? Int ?? 0) },
                                cooldowns: cooldowns)
        var trigger = IdleTrigger(rule, firstVisitCertain: replay["firstVisitCertain"] as? Bool ?? false, dice: dice)
        var asleep = false, fits = true, reduceMotion = false, paused = false
        var signal = EncounterTrigger.Presence.absent
        var onStage = false
        var presence = EncounterTrigger.Presence.absent
        let last = steps.compactMap { $0["at"] as? Double }.max() ?? 0
        for tick in 0...Int((last * 10).rounded()) {
            let at = Double(tick) / 10
            let now = steps.filter { abs(($0["at"] as? Double ?? -1) - at) < 1e-6 }
            for step in now {
                if let set = step["set"] as? [String: Any] {
                    asleep = set["asleep"] as? Bool ?? asleep
                    fits = set["fits"] as? Bool ?? fits
                    reduceMotion = set["reduceMotion"] as? Bool ?? reduceMotion
                    paused = set["paused"] as? Bool ?? paused
                    signal = (set["signal"] as? String).flatMap(EncounterTrigger.Presence.init(rawValue:)) ?? signal
                }
                switch step["event"] as? String {
                case "roundEnded": trigger.roundEnded()
                case "left":
                    trigger.left()
                    onStage = false
                default: break
                }
            }
            presence = trigger.update(dt: 0.1, asleep: asleep, signal: signal, guestOut: !onStage, fits: fits,
                                      reduceMotion: reduceMotion, paused: paused)
            if presence != .absent { onStage = true }
            for step in now {
                guard let expect = step["expect"] as? [String: Any] else { continue }
                check(presence.rawValue == expect["guest"] as? String,
                      "idle replay \(name) at \(at): guest \(presence), expected \(expect["guest"] ?? "")")
                if let rounds = expect["roundsLeft"] as? Int {
                    check(trigger.roundsLeft == rounds,
                          "idle replay \(name) at \(at): \(trigger.roundsLeft) rounds left, expected \(rounds)")
                }
            }
        }
        check(!((trigger.dice as? ScriptedDice)?.ranOut ?? true), "idle replay \(name): enough rolls and cooldowns")
    }
}
