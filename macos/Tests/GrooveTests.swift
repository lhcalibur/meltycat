import CoreGraphics
import Foundation

func grooveTests() {
    var mood = MusicMood()
    check(mood.mode(now: 10, lastSound: nil, certainty: 0.9, tempo: 120, lastBeat: 9.8) == .off, "mood: nothing heard is off")
    check(mood.mode(now: 10, lastSound: 9.9, certainty: 0, tempo: 120, lastBeat: nil) == .sway, "mood: sound without a beat sways")
    check(mood.mode(now: 10, lastSound: 9.9, certainty: 0.55, tempo: 120, lastBeat: 9.7) == .nod, "mood: a steady beat nods")
    check(mood.mode(now: 10.5, lastSound: 10.4, certainty: 0.45, tempo: 120, lastBeat: 10.2) == .nod,
          "mood: a small dip in certainty keeps nodding")
    check(mood.mode(now: 11, lastSound: 10.9, certainty: 0.35, tempo: 120, lastBeat: 10.8) == .sway, "mood: low certainty sways")
    check(mood.mode(now: 11.5, lastSound: 11.4, certainty: 0.45, tempo: 120, lastBeat: 11.3) == .sway,
          "mood: nodding needs 0.5 again to come back")
    check(mood.mode(now: 12, lastSound: 11.9, certainty: 0.9, tempo: 120, lastBeat: 9.0) == .sway, "mood: a beat long gone sways")
    check(mood.mode(now: 13, lastSound: 12.3, certainty: 0.9, tempo: 120, lastBeat: 12.9) == .off, "mood: quiet for 0.7 s is off")

    // Replayed at frame-like steps: no nod in the rubato intro, nodding all through the steady part.
    var replay = MusicMood()
    var modes: [GrooveMode] = []
    for (i, second) in rubatoThenSteady.enumerated() {
        var worst = GrooveMode.nod
        for k in 0..<4 {
            let now = Double(i) + Double(k) * 0.25
            let heard = second.audible ? now : nil
            let beat = second.audible && second.tempo > 0 ? now - 0.2 : nil
            let mode = replay.mode(now: now, lastSound: heard, certainty: second.certainty, tempo: second.tempo,
                                   lastBeat: beat)
            if mode != .nod { worst = mode }
        }
        modes.append(worst)
    }
    let introNods = modes[0..<58].indices.filter { modes[$0] == .nod }
    check(introNods.count <= 6, "mood: a rubato intro nods at most a few seconds, nodded at \(introNods)")
    check(modes[59...62].contains(.nod), "mood: nodding starts within 3 s of the tempo settling")
    let steadySways = modes[64..<196].indices.filter { modes[$0] != .nod }
    check(steadySways.isEmpty, "mood: a held tempo nods even at certainty 0.3, swayed at \(steadySways)")
    check(modes.last == .off, "mood: the end of the song is off")
    var octave = MusicMood()
    for i in 0..<40 {
        let now = Double(i) * 0.25
        _ = octave.mode(now: now, lastSound: now, certainty: 0.32, tempo: i % 13 == 0 ? 75 : 150, lastBeat: now)
    }
    check(octave.mode(now: 10, lastSound: 10, certainty: 0.32, tempo: 150, lastBeat: 10) == .nod,
          "mood: a jump to half the tempo is the same tempo")

    var groove = Groove()
    var t = 0.0
    func run(_ seconds: Double, _ mode: GrooveMode) -> [(nod: CGFloat, tilt: CGFloat)] {
        (0..<Int(seconds * 60)).map { _ in t += 1.0 / 60; return groove.update(now: t, mode: mode) }
    }
    check(run(1, .off).allSatisfy { $0.nod == 0 && $0.tilt == 0 }, "groove: off stays still")
    let swaying = run(3, .sway)
    check(swaying.allSatisfy { $0.nod == 0 && abs($0.tilt) <= 1 }, "groove: sway never nods and stays within reach")
    check(swaying.suffix(60).contains { abs($0.tilt) > 0.5 }, "groove: sway reaches out once faded in")
    check(abs(swaying[0].tilt) < 0.05, "groove: sway fades in")

    let start = t
    groove.add(beats: (1...8).map { start + Double($0) * 0.5 })
    let nodding = run(4.6, .nod)
    func at(_ seconds: Double) -> (nod: CGFloat, tilt: CGFloat) { nodding[Int((seconds - start) * 60) - 1] }
    check(at(start + 3.06).nod > 0.8, "groove: the head dips right on a beat, got \(at(start + 3.06).nod)")
    check(at(start + 3.35).nod < 0.05, "groove: and is back up before the next, got \(at(start + 3.35).nod)")
    check(at(start + 3.02).tilt * at(start + 3.52).tilt < 0, "groove: it leans to the other side each beat")
    check(nodding.allSatisfy { $0.nod <= 1 && abs($0.tilt) <= 1 }, "groove: nod and lean stay within reach")
    let after = run(0.8, .off)
    check(after.last!.nod == 0 && after.last!.tilt == 0, "groove: off fades out within 0.8 s")

    var d = Driver(seed: 3)
    _ = d.jiggle(1)
    d.animation.groove = (nod: 1, tilt: 1)
    let moving = d.jiggle(0.6).last!
    check(moving.grooveNod > 0.9 && moving.grooveTilt > 0.9, "animation: an idle awake cat takes the groove")
    let hunting = d.shake(1.5).last!
    check(hunting.grooveNod == 0 && hunting.grooveTilt == 0, "animation: a hunt stops the groove")
    _ = d.still(2)
    let petted = d.stroke(4).last!
    check(petted.grooveTilt < 0.05, "animation: petting stops the groove, got \(petted.grooveTilt)")
    var g = Driver(seed: 5)
    _ = g.jiggle(1)
    g.animation.groove = (nod: 1, tilt: 1)
    _ = g.jiggle(0.6)
    g.animation.attendGuest(at: CGPoint(x: -20, y: 72), level: 1)
    let attending = g.jiggle(0.6).last!
    check(attending.grooveTilt == 0, "animation: a guest's request comes first")
    var resting = Pose(cursor: CatRenderer.faceCenter)
    resting.grooveTilt = 1
    resting.grooveNod = 1
    check(render(resting) != render(.awake), "renderer: the groove moves the head")
}
