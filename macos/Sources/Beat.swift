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
    // BTT's defaults analyse 44.1 kHz every 128 samples, most of the app's CPU while music plays. At 22.05 kHz with a
    // 512-sample window every 128 samples, each analysis spans the same 23 ms but there are half as many, each half
    // as long: about a quarter of the work. Settings counted in analysis frames are scaled to keep their meaning, and
    // the beat latency was calibrated on a 10-minute Spotify recording against the defaults (median offset 2 ms; the
    // same beats in 89 % overall, and through song changes).
    let analysisRate = 22_050.0
    private static let window: Int32 = 512
    private static let overlap: Int32 = 4
    private static let beatLatency: Int32 = 1_098

    var onBeat: ((Double) -> Void)?
    private let btt: OpaquePointer
    private var resampler: LinearResampler
    private var scratch: [Float] = []

    init(inputRate: Double) {
        // Analysis frames per second, relative to BTT's defaults.
        let scale = (analysisRate / Double(Self.window / Self.overlap))
            / (Double(BTT_SUGGESTED_SAMPLE_RATE) / Double(BTT_SUGGESTED_SPECTRAL_FLUX_STFT_LEN / BTT_SUGGESTED_SPECTRAL_FLUX_STFT_OVERLAP))
        let frames = Int32((Double(BTT_SUGGESTED_OSS_LENGTH) * scale).rounded())
        btt = btt_new(Self.window, Self.overlap, Int32(BTT_SUGGESTED_OSS_FILTER_ORDER), frames, frames, frames, analysisRate,
                      Int32((Double(BTT_DEFAULT_ANALYSIS_LATENCY_ONSET_ADJUSTMENT) * analysisRate
                             / Double(BTT_SUGGESTED_SAMPLE_RATE)).rounded()),
                      Self.beatLatency)
        btt_set_gaussian_tempo_histogram_width(btt, Double(BTT_DEFAULT_GAUSSIAN_TEMPO_HISTOGRAM_WIDTH) * scale)
        btt_set_gaussian_tempo_histogram_decay(btt, pow(BTT_DEFAULT_GAUSSIAN_TEMPO_HISTOGRAM_DECAY, 1 / scale))
        btt_set_beat_prediction_adjustment(btt, Int32((Double(BTT_DEFAULT_BEAT_PREDICTION_ADJUSTMENT) * scale).rounded()))
        btt_set_predicted_beat_trigger_index(btt, Int32((Double(BTT_DEFAULT_PREDICTED_BEAT_TRIGGER_INDEX) * scale).rounded()))
        btt_set_predicted_beat_gaussian_width(btt, Double(BTT_DEFAULT_PREDICTED_BEAT_GAUSSIAN_WIDTH) * scale)
        resampler = LinearResampler(from: inputRate, to: analysisRate)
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
