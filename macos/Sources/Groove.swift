import CoreGraphics
import Foundation

enum GrooveMode { case off, sway, nod }

// What the cat does with what it hears: nod to a steady beat, sway when the beat is unsure, nothing when quiet.
// BTT's tempo certainty alone stays near 0.3-0.45 on many songs with a plain steady beat, and can spike on a beatless
// intro, so a beat counts as steady either at once, above 0.5, or once one tempo (or its double or half) has held for
// 4 s with a median certainty of 0.3 over those 4 s. Nodding stops below 0.4, unless the held tempo's median stays 0.2.
// Chosen with YG: a few seconds of nodding in a beatless intro beat a cat that stays still once the beat is plain.
struct MusicMood {
    static let enter = 0.5
    static let exit = 0.4
    static let heldEnter = 0.3
    static let heldExit = 0.2
    static let holdSeconds = 4.0
    static let window = 4.0
    static let blipSeconds = 2.0
    static let beatGap = 2.0
    static let quietGap = 0.6
    private var steady = false
    private var anchor: Double?
    private var holdStart = 0.0
    private var offSince: Double?
    private var recent: [(at: Double, certainty: Double)] = []
    // For the probe's display: how long the current tempo has held.
    private(set) var heldFor = 0.0

    mutating func mode(now: Double, lastSound: Double?, certainty: Double, tempo: Double, lastBeat: Double?) -> GrooveMode {
        guard let sound = lastSound, now - sound <= Self.quietGap, tempo > 0 else {
            steady = false
            anchor = nil
            recent = []
            heldFor = 0
            return lastSound.map { now - $0 <= Self.quietGap } == true ? .sway : .off
        }
        hold(tempo, now: now)
        recent.removeAll { now - $0.at >= Self.window }
        recent.append((now, certainty))
        let sorted = recent.map(\.certainty).sorted()
        let median = sorted.count % 2 == 1 ? sorted[sorted.count / 2]
            : (sorted[sorted.count / 2 - 1] + sorted[sorted.count / 2]) / 2
        heldFor = now - holdStart
        let held = heldFor >= Self.holdSeconds
        let recentBeat = lastBeat.map { now - $0 <= Self.beatGap } ?? false
        if steady {
            steady = recentBeat && (certainty >= Self.exit || (held && median >= Self.heldExit))
        } else {
            steady = recentBeat && (certainty >= Self.enter || (held && median >= Self.heldEnter))
        }
        return steady ? .nod : .sway
    }

    // A tempo, or its double or half, within 3% keeps the hold; another tempo takes over after 2 s.
    private mutating func hold(_ tempo: Double, now: Double) {
        guard let current = anchor else {
            anchor = tempo
            holdStart = now
            offSince = nil
            return
        }
        var ratio = tempo / current
        while ratio >= 1.5 { ratio /= 2 }
        while ratio < 0.75 { ratio *= 2 }
        if abs(log2(ratio)) < 0.04 {
            offSince = nil
            return
        }
        if offSince == nil { offSince = now }
        if let since = offSince, now - since >= Self.blipSeconds {
            anchor = tempo
            holdStart = now
            offSince = nil
        }
    }
}

// Whether music is playing, for the cat's life rather than its head: held through a track change, a seek or a short
// pause, so a cut neither wakes the cat again nor lets it sink into deep sleep.
struct MusicPresence {
    static let hold = 5.0
    private var lastHeard: Double?

    mutating func update(now: Double, audible: Bool) -> Bool {
        if audible { lastHeard = now }
        return lastHeard.map { now - $0 <= Self.hold } ?? false
    }
}

// The head's motion, from -1 to 1: a dip on each beat with a lean that swaps sides, or a slow sway of its own.
struct Groove {
    static let swayPeriod = 2.6
    static let attack = 0.05
    private(set) var amount: CGFloat = 0
    private var nodBlend: CGFloat = 0
    private var pending: [Double] = []
    private var lastBeat: Double?
    private var period = 0.5
    private var count = 0
    private var lastNow: Double?

    mutating func add(beats: [Double]) {
        pending += beats
        pending.sort()
    }

    mutating func update(now: Double, mode: GrooveMode) -> (nod: CGFloat, tilt: CGFloat) {
        let dt = CGFloat(min(max(now - (lastNow ?? now), 0), 0.1))
        lastNow = now
        while let beat = pending.first, beat <= now {
            pending.removeFirst()
            if let last = lastBeat { period = min(max(beat - last, 0.25), 1.5) }
            lastBeat = beat
            count += 1
        }
        amount = step(amount, mode == .off ? 0 : 1, dt / (mode == .off ? 0.6 : 0.8))
        nodBlend = step(nodBlend, mode == .nod ? 1 : 0, dt / 0.5)
        guard amount > 0 else { return (0, 0) }
        let sway = CGFloat(sin(2 * .pi * now / Self.swayPeriod))
        var dip: CGFloat = 0, lean: CGFloat = 0
        if let last = lastBeat {
            let age = now - last
            let fall = 0.45 * period - Self.attack
            let raw = age < Self.attack ? age / Self.attack : max(0, 1 - (age - Self.attack) / fall)
            dip = smooth(CGFloat(raw))
            lean = (count % 2 == 0 ? 1 : -1) * CGFloat(cos(.pi * min(age / period, 1)))
        }
        return (amount * nodBlend * dip, amount * ((1 - nodBlend) * sway + nodBlend * 0.6 * lean))
    }

    private func step(_ value: CGFloat, _ target: CGFloat, _ by: CGFloat) -> CGFloat {
        value + min(max(target - value, -by), by)
    }

    private func smooth(_ v: CGFloat) -> CGFloat {
        let u = min(max(v, 0), 1)
        return u * u * (3 - 2 * u)
    }
}
