import Foundation

enum TapTarget {
    static let bundlePrefix = "com.spotify.client"

    static func matches(bundleID: String?) -> Bool {
        guard let id = bundleID else { return false }
        return id == bundlePrefix || id.hasPrefix(bundlePrefix + ".")
    }
}

struct TapStats {
    private(set) var peak: Float = 0
    private(set) var sampleCount = 0
    private var sumSquares: Double = 0

    var rms: Double { sampleCount == 0 ? 0 : (sumSquares / Double(sampleCount)).squareRoot() }
    var silent: Bool { peak == 0 }

    mutating func add(samples: UnsafeBufferPointer<Float>) {
        for s in samples {
            let m = abs(s)
            if m > peak { peak = m }
            sumSquares += Double(s) * Double(s)
        }
        sampleCount += samples.count
    }

    mutating func reset() { self = TapStats() }
}

struct SampleClock {
    private var next: Double?
    private(set) var gaps = 0
    private(set) var gapFrames = 0

    mutating func advance(sampleTime: Double, frames: Int) -> Int {
        var gap = 0
        if let expected = next, sampleTime > expected {
            gap = Int(sampleTime - expected)
            gaps += 1
            gapFrames += gap
        }
        next = sampleTime + Double(frames)
        return gap
    }
}

enum HostTicks {
    static func milliseconds(_ ticks: Int64, timebase: (numer: UInt32, denom: UInt32)) -> Double {
        Double(ticks) * Double(timebase.numer) / Double(timebase.denom) / 1_000_000
    }
}
