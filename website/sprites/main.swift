import CoreGraphics
import Foundation
import ImageIO

// Renders the website's sprite sheets with the app's own renderer and animation:
// per skin watch / nap / hunt / night sheets, plus heads.png (the menu-bar heads) and crab.png.
// Usage: sprites <repo> <out-dir>

struct SplitMix64: RandomNumberGenerator {
    var state: UInt64
    mutating func next() -> UInt64 {
        state &+= 0x9E37_79B9_7F4A_7C15
        var z = state
        z = (z ^ (z >> 30)) &* 0xBF58_476D_1CE4_E5B9
        z = (z ^ (z >> 27)) &* 0x94D0_49BB_1331_11EB
        return z ^ (z >> 31)
    }
}

let args = CommandLine.arguments
let repo = URL(fileURLWithPath: args[1])
let out = args[2]
BuiltinSkins.directory = repo.appendingPathComponent("skins")
// Shorthairs first, then longhairs: their heads are different shapes and read oddly mixed.
let skins: [(String, Skin)] = [("uni", .uni), ("orange-tabby", .orangeTabby), ("tuxedo", .tuxedo), ("black", .black),
                               ("li-hua", .liHua), ("ragdoll", .ragdoll), ("ragdoll-mix", .ragdollMix),
                               ("maine-coon", .maineCoon), ("siberian", .siberian)]

let scale: CGFloat = 2
// A hunting cat stands taller than the app's own headroom, so every frame gets extra room on top.
let pad: CGFloat = 40
let fw = Int(CGFloat(CatGeometry.width) * scale), fh = Int((CGFloat(CatGeometry.height) + pad) * scale)
let space = CGColorSpace(name: CGColorSpace.sRGB)!

func save(_ g: CGContext, _ path: String) {
    let dest = CGImageDestinationCreateWithURL(URL(fileURLWithPath: path) as CFURL, "public.png" as CFString, 1, nil)!
    CGImageDestinationAddImage(dest, g.makeImage()!, nil)
    CGImageDestinationFinalize(dest)
}

func canvas(_ w: Int, _ h: Int) -> CGContext {
    let g = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: 0, space: space,
                      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    g.translateBy(x: 0, y: CGFloat(h)); g.scaleBy(x: 1, y: -1)
    return g
}

func sheet(_ path: String, _ poses: [Pose], cols: Int, spec: SkinSpec) {
    let rows = (poses.count + cols - 1) / cols
    let g = canvas(fw * cols, fh * rows)
    for (i, pose) in poses.enumerated() {
        g.saveGState()
        g.translateBy(x: CGFloat((i % cols) * fw), y: CGFloat((i / cols) * fh))
        g.clip(to: CGRect(x: 0, y: 0, width: fw, height: fh))
        g.scaleBy(x: scale, y: scale)
        g.translateBy(x: 0, y: pad)
        CatRenderer.draw(in: g, pose: pose, spec: spec, headroom: CGFloat(CatGeometry.topPadding))
        g.restoreGState()
    }
    save(g, path)
}

func record(seconds: Double, fps: Double, from: Double, cursor: (Double) -> CGPoint) -> [Pose] {
    let anim = Animation(random: SplitMix64(state: 11))
    var poses: [Pose] = []
    var next = from
    for i in 0..<Int(seconds * 60) {
        let t = Double(i) / 60, now = 1000 + t, c = cursor(t)
        anim.observe(now: now, cursor: c, inputTime: 0, scale: 1, overCat: false)
        let pose = anim.sample(now: now, cursor: c, tailDirection: 1, newPerch: i == 0)
        if t >= next { poses.append(pose); next += 1 / fps }
    }
    return poses
}

// Gaze: the head and eyes for a still cursor at each grid point, in the cat's own coordinates.
let gx: [CGFloat] = [-700, -340, -110, 56, 230, 460, 820]
let gy: [CGFloat] = [-360, -110, 53, 230, 480]
let watch = gy.flatMap { y in gx.map { x in Pose(cursor: CGPoint(x: x, y: y)) } }

// Nap: never woken, so it sleeps and dreams from the start.
let nap = record(seconds: 10, fps: 10, from: 4) { _ in CGPoint(x: 330, y: 150) }

// Hunt: wake it with a sweep, then shake fast beside the window and keep shaking.
let hunt = record(seconds: 9, fps: 12, from: 2.5) { t in
    if t < 1 { return CGPoint(x: 330 - 200 * t, y: 150) }
    return CGPoint(x: 300 + 70 * sin(2 * .pi * 5 * t), y: 140 + 20 * sin(2 * .pi * 3 * t))
}

// Night: a dozing cat peeks at a crab 60 units out, then springs up to face it.
let crabAt = CGPoint(x: -60 - CrabRenderer.footprint.width / 2,
                     y: CGFloat(CatGeometry.cornerY) - CrabRenderer.footprint.height / 2)
var night: [Pose] = []
do {
    let anim = Animation(random: SplitMix64(state: 5))
    let still = CGPoint(x: 330, y: 150)
    for i in 0..<(16 * 60) {
        let t = Double(i) / 60, now = 2000 + t
        anim.observe(now: now, cursor: still, inputTime: 0, scale: 1, overCat: false)
        if t >= 6 && t < 10 { anim.dozeForGuest(peekingAt: crabAt) }
        if t >= 10 { anim.attendGuest(at: crabAt, level: 2) }
        let pose = anim.sample(now: now, cursor: still, tailDirection: 1, newPerch: i == 0)
        if (t >= 8.5 && t < 9.5 && i % 10 == 0) || (t >= 13 && t < 14 && i % 10 == 0) { night.append(pose) }
    }
}

for (name, skin) in skins {
    let spec = BuiltinSkins.spec(skin)
    let dir = "\(out)/\(name)"
    try? FileManager.default.createDirectory(atPath: dir, withIntermediateDirectories: true)
    sheet("\(dir)/watch.png", watch, cols: gx.count, spec: spec)
    sheet("\(dir)/nap.png", nap, cols: 10, spec: spec)
    sheet("\(dir)/hunt.png", hunt, cols: 8, spec: spec)
    sheet("\(dir)/night.png", night, cols: night.count, spec: spec)
    print("\(name): watch \(watch.count), nap \(nap.count), hunt \(hunt.count), night \(night.count)")
}

// Heads: the menu-bar head of every skin, 128 px square.
let hp = 128
let hg = canvas(hp * skins.count, hp)
for (i, (_, skin)) in skins.enumerated() {
    hg.saveGState()
    hg.translateBy(x: CGFloat(i * hp), y: 0)
    hg.scaleBy(x: CGFloat(hp) / 32, y: CGFloat(hp) / 32)
    CatRenderer.drawTrayIcon(in: hg, spec: BuiltinSkins.spec(skin))
    hg.restoreGState()
}
save(hg, "\(out)/heads.png")

// Crab: one stepping cycle, then the same crab with its eyes shut.
let cw = Int(CrabRenderer.footprint.width * scale), ch = Int((CrabRenderer.footprint.height + 4) * scale)
let cg = canvas(cw * 9, ch)
for i in 0..<9 {
    cg.saveGState()
    cg.translateBy(x: CGFloat(i * cw), y: 0)
    cg.scaleBy(x: scale, y: scale)
    cg.translateBy(x: CrabRenderer.footprint.width, y: 4 - CGFloat(CatGeometry.cornerY) + CrabRenderer.footprint.height)
    CrabRenderer.draw(in: cg, distance: 0, walk: i < 8 ? CGFloat(i) / 8 * 2 * .pi : 0, blink: i == 8 ? 1 : 0, alpha: 1)
    cg.restoreGState()
}
save(cg, "\(out)/crab.png")
print("frame \(fw)x\(fh), corner \(CatGeometry.cornerX),\(CGFloat(CatGeometry.cornerY) + pad), heads \(skins.count), crab \(cw)x\(ch)")

// Poof: the app's skin-change cloud over 0.55 s at 30 fps, in the cat's own frame so it lays straight on top.
let poofFrames = Int((poofDuration * 30).rounded()) + 1
let pg = canvas(fw * poofFrames, fh)
for i in 0..<poofFrames {
    pg.saveGState()
    pg.translateBy(x: CGFloat(i * fw), y: 0)
    pg.clip(to: CGRect(x: 0, y: 0, width: fw, height: fh))
    pg.scaleBy(x: scale, y: scale)
    pg.translateBy(x: 0, y: pad)
    drawPoof(in: pg, progress: CGFloat(i) / CGFloat(poofFrames - 1))
    pg.restoreGState()
}
save(pg, "\(out)/poof.png")
print("poof \(poofFrames) frames, peak at \(poofPeak)")
