import AppKit
import CoreAudio
import Foundation

func hostSeconds(_ ticks: UInt64) -> Double { HostTicks.milliseconds(Int64(bitPattern: ticks), timebase: tb) / 1000 }

// Feeds the tap's audio to BTT on the IO queue and schedules each represented beat on the main queue.
final class BeatListener {
    private let delay: Double
    private let indicator: BeatIndicator?
    private var tracker: BeatTracker?
    private var clock = BeatClock(rate: 48_000)
    private var channels = 2
    private var frames = 0.0
    private var mono: [Float] = []

    private var lock = os_unfair_lock()
    private var tempo = 0.0
    private var certainty = 0.0
    private var energy = 0.0
    private var energyCount = 0
    private var beatsSinceStatus = 0
    private var leads: [Double] = []
    private var observations: [(t: Double, audible: Bool, tempo: Double, certainty: Double)] = []
    private let started = Date()

    init(delay: Double, indicator: BeatIndicator?) {
        self.delay = delay
        self.indicator = indicator
    }

    func configure(rate: Double, channels: Int) {
        clock = BeatClock(rate: rate)
        self.channels = max(1, channels)
        let tracker = BeatTracker(inputRate: rate)
        tracker.onBeat = { [unowned self] in self.beat(atFrame: $0) }
        self.tracker = tracker
    }

    func hear(input: UnsafePointer<AudioBufferList>, inputTime: UnsafePointer<AudioTimeStamp>) {
        guard let tracker else { return }
        let buffers = UnsafeMutableAudioBufferListPointer(UnsafeMutablePointer(mutating: input))
        guard let first = buffers.first, let data = first.mData else { return }
        let width = buffers.count > 1 ? 1 : channels
        let n = Int(first.mDataByteSize) / MemoryLayout<Float>.size / width
        let samples = data.assumingMemoryBound(to: Float.self)
        clock.anchor(frame: frames, seconds: hostSeconds(inputTime.pointee.mHostTime))
        mono.removeAll(keepingCapacity: true)
        var sum = 0.0
        for i in 0..<n {
            var v: Float = 0
            for c in 0..<width { v += samples[i * width + c] }
            v /= Float(width)
            mono.append(v)
            sum += Double(v * v)
        }
        mono.withUnsafeBufferPointer { tracker.process($0) }
        frames += Double(n)
        os_unfair_lock_lock(&lock)
        tempo = tracker.tempo
        certainty = tracker.certainty
        energy += sum
        energyCount += n
        os_unfair_lock_unlock(&lock)
    }

    private func beat(atFrame index: Double) {
        guard let at = clock.seconds(atFrame: index), let tracker else { return }
        let now = hostSeconds(mach_absolute_time())
        let tempo = tracker.tempo, certainty = tracker.certainty
        os_unfair_lock_lock(&lock)
        leads.append(at - now)
        beatsSinceStatus += 1
        os_unfair_lock_unlock(&lock)
        let indicator = self.indicator
        DispatchQueue.main.asyncAfter(deadline: .now() + max(0, at + delay - now)) {
            indicator?.pulse(tempo: tempo, certainty: certainty)
        }
    }

    func status() -> String {
        os_unfair_lock_lock(&lock)
        let rms = energyCount > 0 ? (energy / Double(energyCount)).squareRoot() : 0
        let audible = rms > 0.001
        let t = Date().timeIntervalSince(started)
        observations.append((t, audible, tempo, certainty))
        let line = String(format: "beat: %@, tempo %.1f, certainty %.3f, beats %d, last lead %.1f ms",
                          audible ? "audible" : "quiet", tempo, certainty, beatsSinceStatus, (leads.last ?? 0) * 1000)
        energy = 0; energyCount = 0; beatsSinceStatus = 0
        os_unfair_lock_unlock(&lock)
        return line
    }

    func summary() -> String {
        os_unfair_lock_lock(&lock)
        defer { os_unfair_lock_unlock(&lock) }
        let heard = observations.filter { $0.audible && $0.t > 5 && $0.tempo > 0 }
        func pct(_ values: [Double], _ p: Double) -> Double {
            let sorted = values.sorted()
            return sorted.isEmpty ? .nan : sorted[min(sorted.count - 1, Int(Double(sorted.count) * p))]
        }
        let c = heard.map(\.certainty)
        let l = leads.map { $0 * 1000 }
        return String(format: "beat summary: %d beats; lead ms min/median/max %.1f/%.1f/%.1f; audible samples after 5 s %d; tempo median %.1f; certainty P10/median/P90 %.3f/%.3f/%.3f",
                      leads.count, l.min() ?? .nan, pct(l, 0.5), l.max() ?? .nan, heard.count, pct(heard.map(\.tempo), 0.5),
                      pct(c, 0.1), pct(c, 0.5), pct(c, 0.9))
    }
}

final class CPUUsage {
    private let wall = Date()
    private let cpu = CPUUsage.now()

    private static func now() -> Double {
        var usage = rusage()
        getrusage(RUSAGE_SELF, &usage)
        func s(_ t: timeval) -> Double { Double(t.tv_sec) + Double(t.tv_usec) / 1_000_000 }
        return s(usage.ru_utime) + s(usage.ru_stime)
    }

    func seconds() -> Double { Date().timeIntervalSince(wall) }
    func percent() -> Double { (CPUUsage.now() - cpu) / max(seconds(), 0.001) * 100 }
}

// Output latency of the default output device: device + safety offset + buffer + first stream, in seconds.
func outputLatencySeconds() -> Double {
    let system = AudioObjectID(kAudioObjectSystemObject)
    let device = read(system, kAudioHardwarePropertyDefaultOutputDevice, AudioObjectID(kAudioObjectUnknown)).1
    func output(_ object: AudioObjectID, _ selector: AudioObjectPropertySelector) -> UInt32 {
        var addr = address(selector, kAudioObjectPropertyScopeOutput)
        var value: UInt32 = 0
        var size = UInt32(MemoryLayout<UInt32>.size)
        return AudioObjectGetPropertyData(object, &addr, 0, nil, &size, &value) == noErr ? value : 0
    }
    var addr = address(kAudioDevicePropertyStreams, kAudioObjectPropertyScopeOutput)
    var size: UInt32 = 0
    var streams: [AudioObjectID] = []
    if AudioObjectGetPropertyDataSize(device, &addr, 0, nil, &size) == noErr, size > 0 {
        streams = [AudioObjectID](repeating: 0, count: Int(size) / MemoryLayout<AudioObjectID>.size)
        _ = AudioObjectGetPropertyData(device, &addr, 0, nil, &size, &streams)
    }
    let streamLatency = streams.first.map { read($0, kAudioStreamPropertyLatency, UInt32(0)).1 } ?? 0
    let rate = read(device, kAudioDevicePropertyNominalSampleRate, Float64(0)).1
    let frames = output(device, kAudioDevicePropertyLatency) + output(device, kAudioDevicePropertySafetyOffset)
        + output(device, kAudioDevicePropertyBufferFrameSize) + streamLatency
    let name = readString(device, kAudioObjectPropertyName) ?? "?"
    log("output device \(name): \(frames) frames at \(rate) Hz")
    return rate > 0 ? Double(frames) / rate : 0
}

// A small floating dot that pulses on each beat: orange when tempo certainty is at least 0.5, grey below.
final class BeatIndicator {
    private var panel: NSPanel?
    private let dot = CALayer()
    private let label = NSTextField(labelWithString: "listening…")

    func show() {
        NSApplication.shared.setActivationPolicy(.accessory)
        let frame = NSRect(x: 0, y: 0, width: 170, height: 150)
        let panel = NSPanel(contentRect: frame, styleMask: [.titled, .nonactivatingPanel, .utilityWindow],
                            backing: .buffered, defer: false)
        panel.title = "Beat"
        panel.level = .floating
        let view = NSView(frame: frame)
        view.wantsLayer = true
        dot.frame = CGRect(x: 45, y: 45, width: 80, height: 80)
        dot.cornerRadius = 40
        dot.backgroundColor = NSColor.systemGray.cgColor
        view.layer?.addSublayer(dot)
        label.frame = NSRect(x: 0, y: 12, width: 170, height: 20)
        label.alignment = .center
        view.addSubview(label)
        panel.contentView = view
        if let screen = NSScreen.main {
            panel.setFrameTopLeftPoint(NSPoint(x: screen.visibleFrame.maxX - 220, y: screen.visibleFrame.maxY - 40))
        }
        panel.orderFrontRegardless()
        self.panel = panel
    }

    func pulse(tempo: Double, certainty: Double) {
        let base = (certainty >= 0.5 ? NSColor.systemOrange : NSColor.systemGray).cgColor
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        dot.backgroundColor = base
        CATransaction.commit()
        let scale = CABasicAnimation(keyPath: "transform.scale")
        scale.fromValue = 1.3
        scale.toValue = 1.0
        scale.duration = 0.16
        let flash = CABasicAnimation(keyPath: "backgroundColor")
        flash.fromValue = NSColor.white.cgColor
        flash.toValue = base
        flash.duration = 0.16
        dot.add(scale, forKey: "scale")
        dot.add(flash, forKey: "flash")
        label.stringValue = String(format: "%.0f BPM · %.2f", tempo, certainty)
    }
}
