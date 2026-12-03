import Foundation

var failures = 0

func check(_ condition: Bool, _ message: String) {
    if !condition {
        failures += 1
        print("FAIL: \(message)")
    }
}

func near(_ a: Double, _ b: Double, _ eps: Double = 1e-6) -> Bool { abs(a - b) < eps }

check(TapTarget.matches(bundleID: "com.spotify.client"), "Spotify main app")
check(TapTarget.matches(bundleID: "com.spotify.client.helper"), "Spotify helper")
check(!TapTarget.matches(bundleID: "com.spotify.clientx"), "lookalike bundle id")
check(!TapTarget.matches(bundleID: "com.apple.Safari"), "other app")
check(!TapTarget.matches(bundleID: nil), "no bundle id")

var stats = TapStats()
let quiet: [Float] = [0, 0, 0, 0]
quiet.withUnsafeBufferPointer { stats.add(samples: $0) }
check(stats.peak == 0 && stats.rms == 0, "silence stays zero")
check(stats.silent, "silence counts as silent")

let loud: [Float] = [0.5, -1.0, 0.5, 0]
loud.withUnsafeBufferPointer { stats.add(samples: $0) }
check(near(Double(stats.peak), 1.0), "peak uses magnitude, got \(stats.peak)")
check(near(stats.rms, (1.5 / 8).squareRoot()), "rms over all samples, got \(stats.rms)")
check(!stats.silent, "signal is not silent")
stats.reset()
check(stats.sampleCount == 0 && stats.peak == 0, "reset clears")

var clock = SampleClock()
check(clock.advance(sampleTime: 1000, frames: 512) == 0, "first buffer has no gap")
check(clock.advance(sampleTime: 1512, frames: 512) == 0, "contiguous buffer")
check(clock.advance(sampleTime: 2536, frames: 512) == 512, "missing buffer reports gap")
check(clock.advance(sampleTime: 3048, frames: 512) == 0, "contiguous after gap")
check(clock.gapFrames == 512 && clock.gaps == 1, "gap totals")

let timebase = (numer: UInt32(125), denom: UInt32(3))
check(near(HostTicks.milliseconds(24_000_000, timebase: timebase), 1000), "ticks to ms with timebase")
check(near(HostTicks.milliseconds(-24_000, timebase: timebase), -1), "negative delta")

beatTests()

if failures == 0 {
    print("audio-tap probe tests passed")
} else {
    print("\(failures) failures")
    exit(1)
}
