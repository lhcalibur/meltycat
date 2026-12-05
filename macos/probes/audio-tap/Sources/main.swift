import AppKit
import CoreAudio
import Foundation

setvbuf(stdout, nil, _IOLBF, 0)

let started = Date()
func log(_ line: String) {
    print(String(format: "[%7.3f] ", Date().timeIntervalSince(started)) + line)
}

var timebase = mach_timebase_info_data_t()
mach_timebase_info(&timebase)
let tb = (numer: timebase.numer, denom: timebase.denom)

func address(_ selector: AudioObjectPropertySelector,
             _ scope: AudioObjectPropertyScope = kAudioObjectPropertyScopeGlobal) -> AudioObjectPropertyAddress {
    AudioObjectPropertyAddress(mSelector: selector, mScope: scope, mElement: kAudioObjectPropertyElementMain)
}

func read<T>(_ object: AudioObjectID, _ selector: AudioObjectPropertySelector, _ initial: T) -> (OSStatus, T) {
    var addr = address(selector)
    var value = initial
    var size = UInt32(MemoryLayout<T>.size)
    let status = withUnsafeMutablePointer(to: &value) { AudioObjectGetPropertyData(object, &addr, 0, nil, &size, $0) }
    return (status, value)
}

func readIDs(_ object: AudioObjectID, _ selector: AudioObjectPropertySelector) -> [AudioObjectID] {
    var addr = address(selector)
    var size: UInt32 = 0
    guard AudioObjectGetPropertyDataSize(object, &addr, 0, nil, &size) == noErr, size > 0 else { return [] }
    var ids = [AudioObjectID](repeating: 0, count: Int(size) / MemoryLayout<AudioObjectID>.size)
    guard AudioObjectGetPropertyData(object, &addr, 0, nil, &size, &ids) == noErr else { return [] }
    return ids
}

func readString(_ object: AudioObjectID, _ selector: AudioObjectPropertySelector) -> String? {
    let (status, value) = read(object, selector, nil as Unmanaged<CFString>?)
    guard status == noErr, let value else { return nil }
    return value.takeRetainedValue() as String
}

struct AudioProcess {
    let id: AudioObjectID
    let pid: pid_t
    let bundleID: String?
    let runningOutput: Bool
}

func audioProcesses() -> [AudioProcess] {
    readIDs(AudioObjectID(kAudioObjectSystemObject), kAudioHardwarePropertyProcessObjectList).map { id in
        AudioProcess(id: id,
                     pid: read(id, kAudioProcessPropertyPID, pid_t(-1)).1,
                     bundleID: readString(id, kAudioProcessPropertyBundleID),
                     runningOutput: read(id, kAudioProcessPropertyIsRunningOutput, UInt32(0)).1 != 0)
    }
}

func spotifyProcesses() -> [AudioProcess] { audioProcesses().filter { TapTarget.matches(bundleID: $0.bundleID) } }

func describe(_ f: AudioStreamBasicDescription) -> String {
    let flags = f.mFormatFlags
    let float = flags & kAudioFormatFlagIsFloat != 0 ? "float" : "int"
    let layout = flags & kAudioFormatFlagIsNonInterleaved != 0 ? "non-interleaved" : "interleaved"
    return "\(f.mSampleRate) Hz, \(f.mChannelsPerFrame) ch, \(f.mBitsPerChannel)-bit \(float), \(layout), \(f.mBytesPerFrame) bytes/frame"
}

final class Meter {
    private var lock = os_unfair_lock()
    private var stats = TapStats()
    private var clock = SampleClock()
    private var callbacks = 0
    private var frames = 0
    private var minFrames = Int.max
    private var maxFrames = 0
    private var latencyMs: [Double] = []
    private var lastHost: UInt64 = 0
    private var maxIntervalMs = 0.0
    private var firstHost: UInt64 = 0
    private var firstSample = 0.0

    func record(now: UnsafePointer<AudioTimeStamp>, input: UnsafePointer<AudioBufferList>,
                inputTime: UnsafePointer<AudioTimeStamp>, bytesPerFrame: UInt32) {
        let buffers = UnsafeMutableAudioBufferListPointer(UnsafeMutablePointer(mutating: input))
        os_unfair_lock_lock(&lock)
        defer { os_unfair_lock_unlock(&lock) }
        var bufferFrames = 0
        for buffer in buffers {
            guard let data = buffer.mData else { continue }
            let count = Int(buffer.mDataByteSize) / MemoryLayout<Float>.size
            stats.add(samples: UnsafeBufferPointer(start: data.assumingMemoryBound(to: Float.self), count: count))
            bufferFrames = max(bufferFrames, Int(buffer.mDataByteSize / max(bytesPerFrame, 1)))
        }
        callbacks += 1
        frames += bufferFrames
        minFrames = min(minFrames, bufferFrames)
        maxFrames = max(maxFrames, bufferFrames)
        let host = now.pointee.mHostTime
        if firstHost == 0 {
            firstHost = inputTime.pointee.mHostTime
            firstSample = inputTime.pointee.mSampleTime
        }
        _ = clock.advance(sampleTime: inputTime.pointee.mSampleTime, frames: bufferFrames)
        latencyMs.append(HostTicks.milliseconds(Int64(bitPattern: host &- inputTime.pointee.mHostTime), timebase: tb))
        if lastHost != 0 {
            maxIntervalMs = max(maxIntervalMs, HostTicks.milliseconds(Int64(bitPattern: host &- lastHost), timebase: tb))
        }
        lastHost = host
    }

    func drain() -> String {
        os_unfair_lock_lock(&lock)
        defer {
            stats.reset()
            callbacks = 0; frames = 0; minFrames = Int.max; maxFrames = 0; latencyMs = []; maxIntervalMs = 0
            os_unfair_lock_unlock(&lock)
        }
        guard callbacks > 0 else { return "callbacks 0" }
        let db = stats.rms > 0 ? String(format: "%.1f dBFS", 20 * log10(stats.rms)) : "-inf"
        let avgLatency = latencyMs.reduce(0, +) / Double(latencyMs.count)
        return String(format: "callbacks %d, frames %d (buf %d-%d), peak %.3f, rms %@, now-input %.1f/%.1f ms avg/max, max interval %.1f ms, gaps %d (%d frames)",
                      callbacks, frames, minFrames, maxFrames, stats.peak, db, avgLatency, latencyMs.max() ?? 0,
                      maxIntervalMs, clock.gaps, clock.gapFrames)
    }
}

@available(macOS 14.2, *)
final class SpotifyTap {
    private(set) var tapID = AudioObjectID(kAudioObjectUnknown)
    private(set) var aggregateID = AudioObjectID(kAudioObjectUnknown)
    private var procID: AudioDeviceIOProcID?
    private let queue = DispatchQueue(label: "meltycat.audiotap.io", qos: .userInteractive)
    let meter = Meter()
    var listener: BeatListener?

    func start(processes: [AudioProcess]) -> Bool {
        let description = CATapDescription(stereoMixdownOfProcesses: processes.map(\.id))
        description.name = "meltycat audio-tap probe"
        description.uuid = UUID()
        description.isPrivate = true
        description.muteBehavior = .unmuted
        var status = AudioHardwareCreateProcessTap(description, &tapID)
        log("AudioHardwareCreateProcessTap -> \(status), tap \(tapID)")
        guard status == noErr else { return false }

        let (formatStatus, format) = read(tapID, kAudioTapPropertyFormat, AudioStreamBasicDescription())
        log("tap format (\(formatStatus)): \(describe(format))")

        let outputDevice = read(AudioObjectID(kAudioObjectSystemObject), kAudioHardwarePropertyDefaultSystemOutputDevice,
                                AudioObjectID(kAudioObjectUnknown)).1
        guard let outputUID = readString(outputDevice, kAudioDevicePropertyDeviceUID) else {
            log("no default output device UID")
            return false
        }
        let aggregate: [String: Any] = [
            kAudioAggregateDeviceNameKey: "meltycat audio-tap probe",
            kAudioAggregateDeviceUIDKey: UUID().uuidString,
            kAudioAggregateDeviceMainSubDeviceKey: outputUID,
            kAudioAggregateDeviceIsPrivateKey: true,
            kAudioAggregateDeviceIsStackedKey: false,
            kAudioAggregateDeviceTapAutoStartKey: true,
            kAudioAggregateDeviceSubDeviceListKey: [[kAudioSubDeviceUIDKey: outputUID]],
            kAudioAggregateDeviceTapListKey: [[kAudioSubTapDriftCompensationKey: true,
                                               kAudioSubTapUIDKey: description.uuid.uuidString]],
        ]
        status = AudioHardwareCreateAggregateDevice(aggregate as CFDictionary, &aggregateID)
        log("AudioHardwareCreateAggregateDevice -> \(status), device \(aggregateID)")
        guard status == noErr else { return false }

        let bytesPerFrame = format.mBytesPerFrame
        let meter = self.meter
        let listener = self.listener
        listener?.configure(rate: format.mSampleRate, channels: Int(format.mChannelsPerFrame))
        status = AudioDeviceCreateIOProcIDWithBlock(&procID, aggregateID, queue) { now, input, inputTime, _, _ in
            meter.record(now: now, input: input, inputTime: inputTime, bytesPerFrame: bytesPerFrame)
            listener?.hear(input: input, inputTime: inputTime)
        }
        log("AudioDeviceCreateIOProcIDWithBlock -> \(status)")
        guard status == noErr else { return false }
        status = AudioDeviceStart(aggregateID, procID)
        log("AudioDeviceStart -> \(status)")
        return status == noErr
    }

    func stop() {
        if let procID {
            log("AudioDeviceStop -> \(AudioDeviceStop(aggregateID, procID))")
            log("AudioDeviceDestroyIOProcID -> \(AudioDeviceDestroyIOProcID(aggregateID, procID))")
            self.procID = nil
        }
        if aggregateID != kAudioObjectUnknown {
            log("AudioHardwareDestroyAggregateDevice -> \(AudioHardwareDestroyAggregateDevice(aggregateID))")
        }
        if tapID != kAudioObjectUnknown {
            log("AudioHardwareDestroyProcessTap -> \(AudioHardwareDestroyProcessTap(tapID))")
        }
        let system = AudioObjectID(kAudioObjectSystemObject)
        let tapLeft = readIDs(system, kAudioHardwarePropertyTapList).contains(tapID)
        let deviceLeft = readIDs(system, kAudioHardwarePropertyDevices).contains(aggregateID)
        log("cleanup check: tap still listed \(tapLeft), aggregate still listed \(deviceLeft)")
        tapID = AudioObjectID(kAudioObjectUnknown)
        aggregateID = AudioObjectID(kAudioObjectUnknown)
    }
}

let arguments = CommandLine.arguments.dropFirst()
let mode = arguments.first ?? "capture"
let seconds = arguments.dropFirst().first.flatMap(Int.init) ?? 30
let offsetMs = arguments.dropFirst(2).first.flatMap(Double.init) ?? 0

func spotifySummary() -> String {
    let found = spotifyProcesses()
    if found.isEmpty { return "Spotify audio processes: none" }
    return "Spotify audio processes: " + found.map { "obj \($0.id) pid \($0.pid) \($0.bundleID ?? "?") output \($0.runningOutput)" }
        .joined(separator: "; ")
}

var keepAlive: [AnyObject] = []

@available(macOS 14.2, *)
func runCapture() -> Never {
    let beat = mode == "beat" || mode == "beat-headless" || mode == "record"
    let usage = CPUUsage()
    let targets = spotifyProcesses()
    guard !targets.isEmpty else {
        log("Spotify has no audio process object yet (start it and play once); nothing to tap")
        exit(3)
    }
    let tap = SpotifyTap()
    let indicator = mode == "beat" ? BeatIndicator() : nil
    if beat {
        let latency = outputLatencySeconds()
        log(String(format: "output device latency %.1f ms, extra offset %.0f ms", latency * 1000, offsetMs))
        let path = mode == "record" ? arguments.dropFirst(3).first : nil
        tap.listener = BeatListener(delay: latency + offsetMs / 1000, indicator: indicator, recordTo: path)
        if let path { log("recording the mono capture stream to \(path)") }
    }
    var finished = false
    func finish(_ reason: String) {
        guard !finished else { return }
        finished = true
        log("stopping: \(reason)")
        log("final second: \(tap.meter.drain())")
        tap.stop()
        if let listener = tap.listener { log(listener.summary()) }
        log(String(format: "cpu %.2f%% of one core over %.0f s (\(mode))", usage.percent(), usage.seconds()))
        exit(0)
    }
    for sig in [SIGINT, SIGTERM] {
        signal(sig, SIG_IGN)
        let source = DispatchSource.makeSignalSource(signal: sig, queue: .main)
        source.setEventHandler { finish("signal \(sig)") }
        source.resume()
        keepAlive.append(source)
    }
    guard tap.start(processes: targets) else {
        tap.stop()
        log("capture could not start")
        exit(4)
    }
    var elapsed = 0
    let timer = DispatchSource.makeTimerSource(queue: .main)
    timer.schedule(deadline: .now() + 1, repeating: 1)
    timer.setEventHandler {
        elapsed += 1
        let playing = spotifyProcesses().map { $0.runningOutput ? "on" : "off" }.joined(separator: ",")
        log("t=\(elapsed)s spotify output [\(playing)] \(tap.meter.drain())")
        if let listener = tap.listener { log("    \(listener.status())") }
        if elapsed >= seconds { finish("duration \(seconds)s reached") }
    }
    timer.resume()
    keepAlive.append(timer)
    if let listener = tap.listener {
        let judge = DispatchSource.makeTimerSource(queue: .main)
        judge.schedule(deadline: .now() + 0.25, repeating: 0.25)
        judge.setEventHandler { listener.judge() }
        judge.resume()
        keepAlive.append(judge)
    }
    if let indicator {
        indicator.show()
        NSApplication.shared.run()
    }
    dispatchMain()
}

log("meltycat audio-tap probe, \(ProcessInfo.processInfo.operatingSystemVersionString), mode \(mode)")
log("audio processes known to Core Audio: \(audioProcesses().count)")
log(spotifySummary())
if mode == "list" { exit(0) }

if #available(macOS 14.2, *) {
    runCapture()
} else {
    log("unsupported: process taps need macOS 14.2 or later; music features stay off")
    exit(2)
}
