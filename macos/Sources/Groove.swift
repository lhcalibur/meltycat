import CoreGraphics
import Foundation

enum GrooveMode { case off, sway, nod }

// What the cat does with what it hears: nod to a steady beat, sway when the beat is unsure, nothing when quiet.
// Tempo certainty only says the tempo has been stable, so nodding starts at 0.5 and stops below 0.4.
struct MusicMood {
    static let enter = 0.5
    static let exit = 0.4
    static let beatGap = 2.0
    static let quietGap = 0.6
    private var steady = false

    mutating func mode(now: Double, lastSound: Double?, certainty: Double, lastBeat: Double?) -> GrooveMode {
        guard let sound = lastSound, now - sound <= Self.quietGap else {
            steady = false
            return .off
        }
        let recentBeat = lastBeat.map { now - $0 <= Self.beatGap } ?? false
        if steady {
            if certainty < Self.exit || !recentBeat { steady = false }
        } else if certainty >= Self.enter && recentBeat {
            steady = true
        }
        return steady ? .nod : .sway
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
