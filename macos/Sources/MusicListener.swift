import CoreAudio
import Foundation

// What the cat heard since the last frame, in host seconds on the same clock as the frames, latency included.
struct Heard {
    var lastSound: Double?
    var lastBeat: Double?
    var certainty = 0.0
    var tempo = 0.0
    var beats: [Double] = []
}

private func address(_ selector: AudioObjectPropertySelector,
                     _ scope: AudioObjectPropertyScope = kAudioObjectPropertyScopeGlobal) -> AudioObjectPropertyAddress {
    AudioObjectPropertyAddress(mSelector: selector, mScope: scope, mElement: kAudioObjectPropertyElementMain)
}

private func value<T>(_ object: AudioObjectID, _ selector: AudioObjectPropertySelector, _ initial: T,
                      scope: AudioObjectPropertyScope = kAudioObjectPropertyScopeGlobal) -> T? {
    var addr = address(selector, scope)
    var result = initial
    var size = UInt32(MemoryLayout<T>.size)
    let status = withUnsafeMutablePointer(to: &result) { AudioObjectGetPropertyData(object, &addr, 0, nil, &size, $0) }
    return status == noErr ? result : nil
}

private func objects(_ object: AudioObjectID, _ selector: AudioObjectPropertySelector,
                     scope: AudioObjectPropertyScope = kAudioObjectPropertyScopeGlobal) -> [AudioObjectID] {
    var addr = address(selector, scope)
    var size: UInt32 = 0
    guard AudioObjectGetPropertyDataSize(object, &addr, 0, nil, &size) == noErr, size > 0 else { return [] }
    var ids = [AudioObjectID](repeating: 0, count: Int(size) / MemoryLayout<AudioObjectID>.size)
    guard AudioObjectGetPropertyData(object, &addr, 0, nil, &size, &ids) == noErr else { return [] }
    return ids
}

private func string(_ object: AudioObjectID, _ selector: AudioObjectPropertySelector) -> String? {
    guard let text = value(object, selector, nil as Unmanaged<CFString>?), let text else { return nil }
    return text.takeRetainedValue() as String
}

private let ticksPerSecond: Double = {
    var info = mach_timebase_info_data_t()
    mach_timebase_info(&info)
    return 1e9 * Double(info.denom) / Double(info.numer)
}()

private func seconds(_ ticks: UInt64) -> Double { Double(ticks) / ticksPerSecond }

enum Spotify {
    static func matches(_ bundleID: String?) -> Bool {
        guard let id = bundleID else { return false }
        return id == "com.spotify.client" || id.hasPrefix("com.spotify.client.")
    }

    // Spotify's audio process objects, and whether any of them is playing sound right now.
    static func processes() -> (ids: [AudioObjectID], playing: Bool) {
        var ids: [AudioObjectID] = [], playing = false
        for id in objects(AudioObjectID(kAudioObjectSystemObject), kAudioHardwarePropertyProcessObjectList)
        where matches(string(id, kAudioProcessPropertyBundleID)) {
            ids.append(id)
            if value(id, kAudioProcessPropertyIsRunningOutput, UInt32(0)) ?? 0 != 0 { playing = true }
        }
        return (ids, playing)
    }
}

// Device, safety offset, buffer and stream latency of the default output: how long after mixing a sound is heard.
private func outputLatency() -> Double {
    let system = AudioObjectID(kAudioObjectSystemObject)
    guard let device = value(system, kAudioHardwarePropertyDefaultOutputDevice, AudioObjectID(kAudioObjectUnknown)),
          let rate = value(device, kAudioDevicePropertyNominalSampleRate, Float64(0)), rate > 0 else { return 0 }
    let out = kAudioObjectPropertyScopeOutput
    let stream = objects(device, kAudioDevicePropertyStreams, scope: out).first
    let frames = (value(device, kAudioDevicePropertyLatency, UInt32(0), scope: out) ?? 0)
        + (value(device, kAudioDevicePropertySafetyOffset, UInt32(0), scope: out) ?? 0)
        + (value(device, kAudioDevicePropertyBufferFrameSize, UInt32(0), scope: out) ?? 0)
        + (stream.flatMap { value($0, kAudioStreamPropertyLatency, UInt32(0)) } ?? 0)
    return Double(frames) / rate
}

// Runs on the tap's queue: downmixes, feeds BTT and keeps what the main thread takes each frame.
private final class Ear {
    private let tracker: BeatTracker
    private var clock: BeatClock
    private let channels: Int
    private let latency: Double
    private var frames = 0.0
    private var mono: [Float] = []

    private var lock = os_unfair_lock()
    private var heard = Heard()
    private var everSound = false

    init(rate: Double, channels: Int, latency: Double) {
        tracker = BeatTracker(inputRate: rate)
        clock = BeatClock(rate: rate)
        self.channels = max(1, channels)
        self.latency = latency
        tracker.onBeat = { [unowned self] frame in
            guard let at = self.clock.seconds(atFrame: frame) else { return }
            os_unfair_lock_lock(&self.lock)
            self.heard.beats.append(at + self.latency)
            self.heard.lastBeat = at + self.latency
            os_unfair_lock_unlock(&self.lock)
        }
    }

    func hear(_ input: UnsafePointer<AudioBufferList>, _ time: UnsafePointer<AudioTimeStamp>) {
        let buffers = UnsafeMutableAudioBufferListPointer(UnsafeMutablePointer(mutating: input))
        guard let first = buffers.first, let data = first.mData else { return }
        let width = buffers.count > 1 ? 1 : channels
        let n = Int(first.mDataByteSize) / MemoryLayout<Float>.size / width
        let samples = data.assumingMemoryBound(to: Float.self)
        let at = seconds(time.pointee.mHostTime)
        clock.anchor(frame: frames, seconds: at)
        mono.removeAll(keepingCapacity: true)
        var sum: Float = 0, peak: Float = 0
        for i in 0..<n {
            var v: Float = 0
            for c in 0..<width { v += samples[i * width + c] }
            v /= Float(width)
            mono.append(v)
            sum += v * v
            peak = max(peak, abs(v))
        }
        mono.withUnsafeBufferPointer { tracker.process($0) }
        frames += Double(n)
        os_unfair_lock_lock(&lock)
        if peak > 0 { everSound = true }
        if n > 0 && (sum / Float(n)).squareRoot() > 0.001 { heard.lastSound = at + latency }
        heard.certainty = tracker.certainty
        heard.tempo = tracker.tempo
        os_unfair_lock_unlock(&lock)
    }

    func take() -> Heard {
        os_unfair_lock_lock(&lock)
        defer {
            heard.beats = []
            os_unfair_lock_unlock(&lock)
        }
        return heard
    }

    var heardAnything: Bool {
        os_unfair_lock_lock(&lock)
        defer { os_unfair_lock_unlock(&lock) }
        return everSound
    }
}

@available(macOS 14.2, *)
private final class SpotifyTap {
    let ids: [AudioObjectID]
    let started: Double
    let ear: Ear
    private var tap = AudioObjectID(kAudioObjectUnknown)
    private var device = AudioObjectID(kAudioObjectUnknown)
    private var proc: AudioDeviceIOProcID?
    private let queue = DispatchQueue(label: "io.github.viztopia.meltycat.music", qos: .userInteractive)

    // Taps only Spotify's processes, privately and without muting them; the tap's audio is never stored.
    init?(ids: [AudioObjectID], now: Double) {
        self.ids = ids
        started = now
        let description = CATapDescription(stereoMixdownOfProcesses: ids)
        description.name = "meltycat music"
        description.uuid = UUID()
        description.isPrivate = true
        description.muteBehavior = .unmuted
        var created = AudioObjectID(kAudioObjectUnknown)
        guard AudioHardwareCreateProcessTap(description, &created) == noErr else { return nil }
        tap = created
        let format = value(tap, kAudioTapPropertyFormat, AudioStreamBasicDescription())
        let system = AudioObjectID(kAudioObjectSystemObject)
        guard let format, format.mSampleRate > 0,
              let output = value(system, kAudioHardwarePropertyDefaultSystemOutputDevice, AudioObjectID(kAudioObjectUnknown)),
              let uid = string(output, kAudioDevicePropertyDeviceUID) else {
            ear = Ear(rate: 48_000, channels: 2, latency: 0)
            stop()
            return nil
        }
        ear = Ear(rate: format.mSampleRate, channels: Int(format.mChannelsPerFrame), latency: outputLatency())
        let aggregate: [String: Any] = [
            kAudioAggregateDeviceNameKey: "meltycat music",
            kAudioAggregateDeviceUIDKey: UUID().uuidString,
            kAudioAggregateDeviceMainSubDeviceKey: uid,
            kAudioAggregateDeviceIsPrivateKey: true,
            kAudioAggregateDeviceIsStackedKey: false,
            kAudioAggregateDeviceTapAutoStartKey: true,
            kAudioAggregateDeviceSubDeviceListKey: [[kAudioSubDeviceUIDKey: uid]],
            kAudioAggregateDeviceTapListKey: [[kAudioSubTapDriftCompensationKey: true,
                                               kAudioSubTapUIDKey: description.uuid.uuidString]],
        ]
        var made = AudioObjectID(kAudioObjectUnknown)
        guard AudioHardwareCreateAggregateDevice(aggregate as CFDictionary, &made) == noErr else {
            stop()
            return nil
        }
        device = made
        let ear = self.ear
        guard AudioDeviceCreateIOProcIDWithBlock(&proc, device, queue, { _, input, time, _, _ in
            ear.hear(input, time)
        }) == noErr, AudioDeviceStart(device, proc) == noErr else {
            stop()
            return nil
        }
    }

    func stop() {
        if let proc {
            AudioDeviceStop(device, proc)
            AudioDeviceDestroyIOProcID(device, proc)
            self.proc = nil
        }
        if device != kAudioObjectUnknown { AudioHardwareDestroyAggregateDevice(device) }
        if tap != kAudioObjectUnknown { AudioHardwareDestroyProcessTap(tap) }
        device = AudioObjectID(kAudioObjectUnknown)
        tap = AudioObjectID(kAudioObjectUnknown)
    }
}

// Listens to Spotify only while the music test is on and Spotify is playing, and lets go after 5 quiet seconds.
// Exact silence from the start, while Spotify says it plays, is what a refused permission looks like.
final class MusicListener {
    static var available: Bool {
        if #available(macOS 14.2, *) { return true }
        return false
    }

    private var tap: AnyObject?
    private var quietSince: Double?
    private(set) var notHearing = false

    func poll(enabled: Bool, now: Double) {
        guard #available(macOS 14.2, *) else { return }
        guard enabled else {
            stop()
            return
        }
        let spotify = Spotify.processes()
        if spotify.playing { quietSince = nil } else if quietSince == nil { quietSince = now }
        if let running = tap as? SpotifyTap {
            let gone = quietSince.map { now - $0 > 5 } ?? false
            if gone || Set(running.ids) != Set(spotify.ids) { stop() }
        }
        if tap == nil && spotify.playing {
            tap = SpotifyTap(ids: spotify.ids, now: now)
        }
        if let running = tap as? SpotifyTap {
            notHearing = spotify.playing && now - running.started > 3 && !running.ear.heardAnything
        } else {
            notHearing = false
        }
    }

    func take() -> Heard {
        guard #available(macOS 14.2, *), let running = tap as? SpotifyTap else { return Heard() }
        return running.ear.take()
    }

    func stop() {
        if #available(macOS 14.2, *) { (tap as? SpotifyTap)?.stop() }
        tap = nil
        quietSince = nil
        notHearing = false
    }
}
