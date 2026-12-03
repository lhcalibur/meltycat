import CoreServices
import Foundation

// Watches this Mac's own Trash folder. Only the folder's link count is read, never its contents or the paths FSEvents
// reports, so no Full Disk Access is needed. Other volumes' Trash folders, iCloud and rm are not seen.
final class TrashWatcher {
    private var stream: FSEventStreamRef?
    private var count = TrashCount()
    private let folder = NSHomeDirectory() + "/.Trash"
    private let onThrown: () -> Void

    init(onThrown: @escaping () -> Void) {
        self.onThrown = onThrown
        _ = count.update(Self.items(folder))
        var context = FSEventStreamContext(version: 0, info: Unmanaged.passUnretained(self).toOpaque(), retain: nil,
                                           release: nil, copyDescription: nil)
        let callback: FSEventStreamCallback = { _, info, _, _, _, _ in
            guard let info else { return }
            Unmanaged<TrashWatcher>.fromOpaque(info).takeUnretainedValue().changed()
        }
        guard let stream = FSEventStreamCreate(nil, callback, &context, [folder] as CFArray,
                                               FSEventStreamEventId(kFSEventStreamEventIdSinceNow), 0.3,
                                               FSEventStreamCreateFlags(kFSEventStreamCreateFlagNone)) else { return }
        self.stream = stream
        FSEventStreamSetDispatchQueue(stream, .main)
        FSEventStreamStart(stream)
    }

    deinit {
        guard let stream else { return }
        FSEventStreamStop(stream)
        FSEventStreamInvalidate(stream)
        FSEventStreamRelease(stream)
    }

    private func changed() {
        if count.update(Self.items(folder)) { onThrown() }
    }

    private static func items(_ folder: String) -> Int? {
        var info = stat()
        guard lstat(folder, &info) == 0 else { return nil }
        return Int(info.st_nlink)
    }
}
