import CoreGraphics

// All rects here use a top-left origin with y down, like CGWindowList and the Windows build.
struct Placement: Equatable {
    var origin: CGPoint
    var scale: CGFloat
    var tailDirection: CGFloat
    var topPadding: CGFloat

    var size: CGSize {
        CGSize(width: CGFloat(CatGeometry.width) * scale, height: CGFloat(CatGeometry.height) * scale + topPadding)
    }

    func localCursor(_ cursor: CGPoint) -> CGPoint {
        CGPoint(x: (cursor.x - origin.x) / scale, y: (cursor.y - origin.y - topPadding) / scale)
    }
}

private func covers(_ outer: CGRect, _ inner: CGRect) -> Bool {
    outer.minX <= inner.minX + 1 && outer.minY <= inner.minY + 1
        && outer.maxX >= inner.maxX - 1 && outer.maxY >= inner.maxY - 1
}

// The app's windows, front to back. Field editors and menus such as Chrome's extensions menu are separate
// layer-0 windows lying inside a larger window of the same app; the cat belongs on that one.
func perchWindowIndex(_ frames: [CGRect]) -> Int? {
    frames.indices.first { i in
        !frames.indices.contains { j in
            j != i && covers(frames[j], frames[i]) && frames[j].width * frames[j].height > frames[i].width * frames[i].height
        }
    }
}

struct FrontWindow: Equatable {
    var pid: pid_t
    var id: CGWindowID
    var frame: CGRect
}

// Every app's windows, front to back. The cat moves to the front app's window once that app has raised it above every
// other app's. Clicking the desktop, or dragging a file from it to the Trash, brings Finder forward without raising
// its windows: one of them may show elsewhere on the screen, but the reader is still where they were. Then the cat
// stays on the window it was on if that one's corner still shows, or else takes the top window.
func perchWindow(in windows: [FrontWindow], app pid: pid_t, previous: CGWindowID?) -> FrontWindow? {
    func front(of pid: pid_t) -> FrontWindow? {
        let own = windows.filter { $0.pid == pid }
        return perchWindowIndex(own.map(\.frame)).map { own[$0] }
    }
    func shows(_ window: FrontWindow) -> Bool {
        let corner = CGPoint(x: window.frame.maxX - 2, y: window.frame.minY + 2)
        return !windows.prefix { $0.id != window.id }.contains { $0.pid != window.pid && $0.frame.contains(corner) }
    }
    func raised(_ window: FrontWindow) -> Bool {
        !windows.prefix { $0.id != window.id }.contains { $0.pid != window.pid }
    }
    if let chosen = front(of: pid), raised(chosen) { return chosen }
    if let kept = windows.first(where: { $0.id == previous }), shows(kept) { return kept }
    return windows.first.flatMap { front(of: $0.pid) }
}

// An ordinary window on screen, from the window server's description; titles are never read, so no screen recording
// prompt. Minimised windows and those on other Spaces carry no on-screen flag.
func listedWindow(_ info: [String: Any]) -> FrontWindow? {
    guard info[kCGWindowIsOnscreen as String] as? Bool == true,
          let owner = info[kCGWindowOwnerPID as String] as? pid_t,
          info[kCGWindowLayer as String] as? Int == 0,
          (info[kCGWindowAlpha as String] as? Double ?? 1) > 0,
          let id = info[kCGWindowNumber as String] as? CGWindowID,
          let bounds = info[kCGWindowBounds as String],
          let frame = CGRect(dictionaryRepresentation: bounds as! CFDictionary), !frame.isEmpty else { return nil }
    return FrontWindow(pid: owner, id: id, frame: frame)
}

// CGWindowListCreateDescriptionFromArray takes window ids as the array's raw values, not as numbers.
func windowIDArray(_ ids: [CGWindowID]) -> CFArray {
    var values = ids.map { UnsafeRawPointer(bitPattern: UInt($0)) }
    return CFArrayCreate(nil, &values, values.count, nil)
}

// Listing every window on screen each frame kept the window server busy in proportion to how many were open. The
// cat follows the one window it sits on, which is cheap to ask for: every frame while the mouse is held, as when the
// window is dragged, or while the window moves on its own, as when a click on the wallpaper slides every window aside,
// and otherwise 15 times a second. It lists them all only a few times a second (for windows that
// come to cover it), when another app comes forward, or when the followed window has gone. Nil: no need to look.
struct WindowLookup {
    enum Query: Equatable {
        case all
        case one(CGWindowID)
    }

    static let fullInterval = 0.25
    static let followInterval = 1.0 / 15
    static let settleInterval = 0.5
    private var app: pid_t?
    private var seen: FrontWindow?
    private var lastMoved = -Double.infinity
    private var lastFull = -Double.infinity
    private var lastLook = -Double.infinity

    mutating func next(now: Double, app pid: pid_t, tracked: FrontWindow?, holding: Bool) -> Query? {
        if let tracked, let seen, tracked.id == seen.id, tracked.frame != seen.frame { lastMoved = now }
        seen = tracked
        guard let tracked, pid == app, now - lastFull < Self.fullInterval else {
            app = pid
            lastFull = now
            lastLook = now
            return .all
        }
        let moving = now - lastMoved < Self.settleInterval
        guard holding || moving || now - lastLook >= Self.followInterval else { return nil }
        lastLook = now
        return .one(tracked.id)
    }

    mutating func lost() { lastFull = -.infinity }
}

// The cat's size as the person sets it, 50%–150% of the usual cat. The slider moves in 5% steps and settles on
// a tick it comes close to, so the usual size is easy to find again.
enum CatSize {
    static let range: ClosedRange<CGFloat> = 0.5...1.5
    static let ticks: [CGFloat] = [0.5, 0.75, 1, 1.25, 1.5]
    static let step: CGFloat = 0.05
    static let pull: CGFloat = 0.035

    static func snapped(_ value: CGFloat) -> CGFloat {
        let clamped = min(max(value, range.lowerBound), range.upperBound)
        if let tick = ticks.first(where: { abs($0 - clamped) <= pull }) { return tick }
        // Whole percents, so 85% is exactly 0.85 rather than seventeen steps of 0.05.
        return (clamped / step).rounded() * (step * 100) / 100
    }

    static func stored(_ value: Double?) -> CGFloat {
        guard let value, value.isFinite else { return 1 }
        return snapped(CGFloat(value))
    }

    static func percent(_ value: CGFloat) -> String { "\(Int((value * 100).rounded()))%" }
}

func findPlacement(frame: CGRect, screen: CGRect, work: CGRect, size: CGFloat = 1) -> Placement? {
    // Zoomed Mac windows fill the work area rather than the whole display.
    if covers(frame, screen) || covers(frame, work) { return nil }

    let scale = min(size, work.width / CGFloat(CatGeometry.width), work.height / CGFloat(CatGeometry.height))
    if scale <= 0 { return nil }
    if frame.maxX <= work.minX || frame.minX >= work.maxX || frame.maxY <= work.minY || frame.minY >= work.maxY {
        return nil
    }

    let points = { (value: Int) in CGFloat(value) * scale }
    let desiredX = frame.maxX - points(CatGeometry.cornerX)
    let normalTop = frame.minY - points(CatGeometry.cornerY)
    // A cat pushed back inside the screen would float over the window, so it only appears where it fits on the
    // corner. One point of slack absorbs rounding; the tail may still fold inward and the headroom shrink.
    if frame.maxX > work.maxX + 1 || desiredX < work.minX - 1 || normalTop < work.minY - 1
        || normalTop + points(CatGeometry.height) > work.maxY + 1 {
        return nil
    }
    let tailOutside = desiredX + points(CatGeometry.width) <= work.maxX
    let rightLimit = work.maxX - points(tailOutside ? CatGeometry.width : CatGeometry.foldedRight)
    let topPadding = max(0, min(points(CatGeometry.topPadding), normalTop - work.minY))
    return Placement(origin: CGPoint(x: min(max(desiredX, work.minX), rightLimit), y: normalTop - topPadding),
                     scale: scale, tailDirection: tailOutside ? 1 : -1, topPadding: topPadding)
}

// AppKit puts the origin at the bottom-left of the primary display; flipping is its own inverse.
func flipToTopLeft(_ rect: CGRect, primaryHeight: CGFloat) -> CGRect {
    CGRect(x: rect.minX, y: primaryHeight - rect.maxY, width: rect.width, height: rect.height)
}
