import CoreGraphics
import Foundation
import ImageIO

// Renders the website's small sprite sheets with the app's own renderers: heads.png (the menu-bar heads),
// crab.png and poof.png. The cat itself is drawn live by public/cat.js.
// Usage: sprites <repo> <out-dir>

let args = CommandLine.arguments
let repo = URL(fileURLWithPath: args[1])
let out = args[2]
BuiltinSkins.directory = repo.appendingPathComponent("skins")
// Shorthairs first, then longhairs: their heads are different shapes and read oddly mixed.
let skins: [(String, Skin)] = [("uni", .uni), ("orange-tabby", .orangeTabby), ("tuxedo", .tuxedo), ("black", .black),
                               ("li-hua", .liHua), ("ragdoll", .ragdoll), ("ragdoll-mix", .ragdollMix),
                               ("maine-coon", .maineCoon), ("siberian", .siberian), ("scottish-fold", .scottishFold)]

let scale: CGFloat = 2
// The page draws the cat with 40 units of headroom above the app's canvas, so the poof frames get it too.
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
print("heads \(skins.count), crab \(cw)x\(ch)")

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
