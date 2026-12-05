import Foundation

private func kicks(bpm: Double, seconds: Double, rate: Double, firstAt: Double) -> (samples: [Float], beats: [Double]) {
    var samples = [Float](repeating: 0, count: Int(seconds * rate))
    var beats: [Double] = []
    var t = firstAt
    var seed: UInt32 = 1
    while t < seconds - 0.3 {
        beats.append(t)
        let start = Int(t * rate)
        for i in 0..<Int(0.12 * rate) where start + i < samples.count {
            let decay = Float(exp(-Double(i) / (0.02 * rate)))
            seed = seed &* 1_664_525 &+ 1_013_904_223
            let noise = Float(Int32(bitPattern: seed)) / Float(Int32.max)
            let thump = Float(sin(2 * .pi * 60 * Double(i) / rate))
            samples[start + i] = 0.5 * decay * (0.6 * thump + 0.4 * noise)
        }
        t += 60 / bpm
    }
    return (samples, beats)
}

func beatTests() {
    var resampler = LinearResampler(from: 48_000, to: 44_100)
    let tone = (0..<48_000).map { Float(sin(2 * .pi * 1_000 * Double($0) / 48_000)) }
    var whole: [Float] = []
    tone.withUnsafeBufferPointer { resampler.process($0, into: &whole) }
    check(abs(whole.count - 44_100) <= 1, "resampler: one second in gives one second out, got \(whole.count)")
    let crossings = zip(whole, whole.dropFirst()).filter { $0 < 0 && $1 >= 0 }.count
    check(abs(crossings - 1_000) <= 1, "resampler: a 1 kHz tone stays 1 kHz, got \(crossings)")

    var chunked = LinearResampler(from: 48_000, to: 44_100)
    var pieces: [Float] = []
    tone.withUnsafeBufferPointer { all in
        var offset = 0
        while offset < all.count {
            let n = min(512, all.count - offset)
            chunked.process(UnsafeBufferPointer(rebasing: all[offset..<offset + n]), into: &pieces)
            offset += n
        }
    }
    check(pieces.count == whole.count && zip(pieces, whole).allSatisfy { abs($0 - $1) < 1e-6 },
          "resampler: 512-frame chunks match one pass")
    check(abs(resampler.inputIndex(ofOutput: 44_100) - 48_000) < 1e-6, "resampler: output index maps back to input")

    var clock = BeatClock(rate: 48_000)
    check(clock.seconds(atFrame: 10) == nil, "clock: no anchor yet")
    clock.anchor(frame: 0, seconds: 100)
    clock.anchor(frame: 4_800, seconds: 100.1005)
    check(near(clock.seconds(atFrame: 9_600) ?? 0, 100.2005), "clock: frames after the last anchor")
    check(near(clock.seconds(atFrame: 2_400) ?? 0, 100.0505), "clock: frames before it use the same anchor")

    let rate = 48_000.0
    let song = kicks(bpm: 120, seconds: 20, rate: rate, firstAt: 0.25)
    let tracker = BeatTracker(inputRate: rate)
    check(tracker.analysisRate == 22_050, "tracker: analyses at 22.05 kHz, a quarter of BTT's default work")
    var found: [Double] = []
    tracker.onBeat = { found.append($0 / rate) }
    song.samples.withUnsafeBufferPointer { all in
        var offset = 0
        while offset < all.count {
            let n = min(512, all.count - offset)
            tracker.process(UnsafeBufferPointer(rebasing: all[offset..<offset + n]))
            offset += n
        }
    }
    check(abs(tracker.tempo - 120) < 2, "tracker: 120 BPM kicks read as 120, got \(tracker.tempo)")
    check(tracker.certainty > 0.5, "tracker: a steady kick is certain, got \(tracker.certainty)")
    let late = found.filter { $0 > 8 }
    let errors = late.map { beat in song.beats.map { abs($0 - beat) }.min() ?? 1 }
    let sorted = errors.sorted()
    let median = sorted.isEmpty ? 1 : sorted[sorted.count / 2]
    check(late.count >= 20, "tracker: beats keep coming, got \(late.count) after 8 s")
    check(median < 0.05, "tracker: beats land on the kicks, median error \(Int(median * 1000)) ms")
    print(String(format: "tracker: tempo %.2f, certainty %.3f, beats after 8 s %d, median error %.1f ms",
                 tracker.tempo, tracker.certainty, late.count, median * 1000))

    let silent = BeatTracker(inputRate: rate)
    var silentBeats = 0
    silent.onBeat = { _ in silentBeats += 1 }
    let zeros = [Float](repeating: 0, count: 512)
    zeros.withUnsafeBufferPointer { z in for _ in 0..<(48_000 * 10 / 512) { silent.process(z) } }
    check(silentBeats == 0, "tracker: silence gives no beats, got \(silentBeats)")
}
