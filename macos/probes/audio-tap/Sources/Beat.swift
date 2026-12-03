import Foundation

// Streaming linear-interpolation resampler. Good enough for onset detection; BTT keeps its 44.1 kHz defaults.
struct LinearResampler {
    let step: Double
    private var position = 0.0
    private var previous: Float = 0

    init(from input: Double, to output: Double) { step = input / output }

    func inputIndex(ofOutput index: Double) -> Double { index * step }

    mutating func process(_ input: UnsafeBufferPointer<Float>, into out: inout [Float]) {
        let n = input.count
        guard n > 0 else { return }
        while position < Double(n - 1) {
            let i = Int(position.rounded(.down))
            let a = i < 0 ? previous : input[i]
            let b = input[i + 1]
            out.append(a + (b - a) * Float(position - Double(i)))
            position += step
        }
        position -= Double(n)
        previous = input[n - 1]
    }
}

// Maps a capture frame index to host seconds through the most recent callback's timestamp.
struct BeatClock {
    let rate: Double
    private var frame = 0.0
    private var at = 0.0
    private var anchored = false

    init(rate: Double) { self.rate = rate }

    mutating func anchor(frame: Double, seconds: Double) {
        self.frame = frame
        at = seconds
        anchored = true
    }

    func seconds(atFrame index: Double) -> Double? {
        anchored ? at + (index - frame) / rate : nil
    }
}

// The vendored BTT, fed mono audio at the capture rate. onBeat gets the represented beat as a capture frame index.
final class BeatTracker {
    var onBeat: ((Double) -> Void)?
    private let btt: OpaquePointer
    private var resampler: LinearResampler
    private var scratch: [Float] = []

    init(inputRate: Double) {
        btt = btt_new_default()
        resampler = LinearResampler(from: inputRate, to: Double(BTT_SUGGESTED_SAMPLE_RATE))
        btt_set_beat_tracking_callback(btt, { context, sampleTime in
            let tracker = Unmanaged<BeatTracker>.fromOpaque(context!).takeUnretainedValue()
            tracker.onBeat?(tracker.resampler.inputIndex(ofOutput: Double(sampleTime)))
        }, Unmanaged.passUnretained(self).toOpaque())
    }

    deinit { btt_destroy(btt) }

    var tempo: Double { btt_get_tempo_bpm(btt) }
    var certainty: Double { btt_get_tempo_certainty(btt) }

    func process(_ mono: UnsafeBufferPointer<Float>) {
        scratch.removeAll(keepingCapacity: true)
        resampler.process(mono, into: &scratch)
        scratch.withUnsafeMutableBufferPointer { btt_process(btt, $0.baseAddress, Int32($0.count)) }
    }
}
