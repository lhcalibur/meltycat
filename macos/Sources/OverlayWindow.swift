import AppKit

final class CatView: NSView {
    var pose = Pose.awake
    var spec: SkinSpec?
    var placement: Placement?
    var guest: EncounterRuntime.Guest?
    var scripted: (show: ScriptedShow, asset: EncounterSpec.Asset?)?
    // Points the overlay reaches above the cat's headroom, for something falling from higher up.
    var lift: CGFloat = 0
    // Cleared when the skin changes; remade when the pixel grid under the cat moves.
    var layers: CatRenderer.Layers?

    override var isFlipped: Bool { true }

    override func draw(_ dirtyRect: NSRect) {
        guard let placement, let spec, let g = NSGraphicsContext.current?.cgContext else { return }
        g.clear(bounds)
        // A guest widens the overlay to the left; the cat keeps its place at the right.
        let shift = CGPoint(x: (guest?.extent ?? scripted?.show.extent ?? 0) * placement.scale, y: placement.topPadding + lift)
        g.translateBy(x: shift.x, y: shift.y)
        g.scaleBy(x: placement.scale, y: placement.scale)
        let backing = window?.backingScaleFactor ?? 2
        let pixelScale = backing * placement.scale
        let offset = CGPoint(x: shift.x * backing, y: shift.y * backing)
        let colorSpace = window?.colorSpace?.cgColorSpace ?? CGColorSpace(name: CGColorSpace.sRGB)!
        if layers?.pixelScale != pixelScale || layers?.offset != offset || layers?.colorSpace != colorSpace {
            layers = CatRenderer.Layers(pixelScale: pixelScale, offset: offset, colorSpace: colorSpace)
        }
        if let guest { CrabRenderer.draw(in: g, distance: guest.distance, walk: guest.walk, blink: guest.blink,
                                              alpha: guest.alpha, bubbleAge: guest.bubbleAge, bubblePop: guest.bubblePop) }
        CatRenderer.draw(in: g, pose: pose, spec: spec, headroom: placement.topPadding / placement.scale, layers: layers)
        // In front of the cat: things land on it.
        if let scripted, let asset = scripted.asset, let shown = scripted.show.shown {
            ScriptedRenderer.draw(asset, shown, in: g)
        }
    }
}

final class OverlayWindow: NSPanel {
    let catView = CatView()

    init() {
        super.init(contentRect: .zero, styleMask: [.borderless, .nonactivatingPanel], backing: .buffered, defer: false)
        isOpaque = false
        backgroundColor = .clear
        hasShadow = false
        ignoresMouseEvents = true
        isReleasedWhenClosed = false
        level = .floating
        collectionBehavior = [.canJoinAllSpaces, .fullScreenAuxiliary, .stationary, .ignoresCycle]
        // The system's own zoom and fade when ordering in and out would fight the cat's animation.
        animationBehavior = .none
        contentView = catView
    }

    override var canBecomeKey: Bool { false }
    override var canBecomeMain: Bool { false }
}

// A puff of cloud where the cat arrives or leaves. A leaving cat is drawn here too, so the main overlay is free to
// show the cat somewhere else at the same time.
final class PoofView: NSView {
    var progress: CGFloat = 0
    var leaving: (pose: Pose, spec: SkinSpec)?
    var placement: Placement?
    var reduceMotion = false

    override var isFlipped: Bool { true }

    override func draw(_ dirtyRect: NSRect) {
        guard let placement, let g = NSGraphicsContext.current?.cgContext else { return }
        g.clear(bounds)
        g.translateBy(x: poofMargin * placement.scale, y: poofMargin * placement.scale + placement.topPadding)
        g.scaleBy(x: placement.scale, y: placement.scale)
        if let leaving {
            g.saveGState()
            g.setAlpha(reduceMotion ? 1 - progress : poofCatAlpha(appearing: false, progress: progress))
            g.beginTransparencyLayer(auxiliaryInfo: nil)
            CatRenderer.draw(in: g, pose: leaving.pose, spec: leaving.spec, headroom: placement.topPadding / placement.scale)
            g.endTransparencyLayer()
            g.restoreGState()
        }
        if !reduceMotion { drawPoof(in: g, progress: progress) }
    }
}

final class PoofWindow: NSPanel {
    let poofView = PoofView()
    let start: TimeInterval

    // `frame` is the cat's overlay frame in AppKit coordinates.
    init(around frame: NSRect, placement: Placement, start: TimeInterval, leaving: (pose: Pose, spec: SkinSpec)?,
         reduceMotion: Bool) {
        self.start = start
        let margin = poofMargin * placement.scale
        super.init(contentRect: frame.insetBy(dx: -margin, dy: -margin), styleMask: [.borderless, .nonactivatingPanel],
                   backing: .buffered, defer: false)
        isOpaque = false
        backgroundColor = .clear
        hasShadow = false
        ignoresMouseEvents = true
        isReleasedWhenClosed = false
        level = .floating
        collectionBehavior = [.canJoinAllSpaces, .fullScreenAuxiliary, .stationary, .ignoresCycle]
        // The system's own zoom and fade when ordering in and out would fight the cat's animation.
        animationBehavior = .none
        poofView.placement = placement
        poofView.leaving = leaving
        poofView.reduceMotion = reduceMotion
        contentView = poofView
    }

    override var canBecomeKey: Bool { false }
    override var canBecomeMain: Bool { false }

    // False once the effect is over and the window has gone.
    func advance(to now: TimeInterval) -> Bool {
        let progress = CGFloat((now - start) / poofDuration)
        if progress >= 1 {
            orderOut(nil)
            return false
        }
        poofView.progress = max(0, progress)
        poofView.needsDisplay = true
        return true
    }
}

struct Perch {
    var windowID: CGWindowID
    var placement: Placement
}

var primaryScreenHeight: CGFloat { NSScreen.screens.first?.frame.height ?? 0 }

// Reads only window bounds, owner and layer; window titles would trigger the screen recording prompt.
// Safe off the main thread, which matters: the window server can take several milliseconds to answer while busy.
func queryFrontWindow(of pid: pid_t, previous: CGWindowID?) -> FrontWindow? {
    guard let windows = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements], kCGNullWindowID)
            as? [[String: Any]] else { return nil }
    return perchWindow(in: windows.compactMap(listedWindow), app: pid, previous: previous)
}

// The one window the cat sits on, where it is now; nil once it is closed, minimised or moved to another Space.
func queryWindow(_ id: CGWindowID) -> FrontWindow? {
    guard let described = CGWindowListCreateDescriptionFromArray(windowIDArray([id])) as? [[String: Any]] else { return nil }
    return described.first.flatMap(listedWindow)
}

func findPerch(on window: FrontWindow) -> Perch? {
    let frame = window.frame
    let height = primaryScreenHeight
    let screens = NSScreen.screens.map {
        (frame: flipToTopLeft($0.frame, primaryHeight: height), work: flipToTopLeft($0.visibleFrame, primaryHeight: height))
    }
    let corner = CGPoint(x: frame.maxX - 1, y: frame.minY)
    let area = { (rect: CGRect) in rect.isNull ? 0 : rect.width * rect.height }
    guard let screen = screens.first(where: { $0.frame.contains(corner) })
            ?? screens.filter({ $0.frame.intersects(frame) }).max(by: {
                area($0.frame.intersection(frame)) < area($1.frame.intersection(frame))
            }),
          let placement = findPlacement(frame: frame, screen: screen.frame, work: screen.work, size: Settings.catSize)
          else { return nil }
    return Perch(windowID: window.id, placement: placement)
}
