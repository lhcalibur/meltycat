// Renders a spread of poses for every built-in skin with the app's Swift renderer (ref.png) and writes the
// poses (poses.json), so port-check/index.html can draw the same poses with public/cat.js and compare them.
// Usage: port-check <repo> <out-dir>
import CoreGraphics
import Foundation
import ImageIO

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
let out = CommandLine.arguments[2]
BuiltinSkins.directory = URL(fileURLWithPath: CommandLine.arguments[1]).appendingPathComponent("skins")
let skins: [Skin] = [.uni, .orangeTabby, .tuxedo, .black, .liHua, .ragdoll, .ragdollMix, .maineCoon, .siberian]
let scale: CGFloat = 2, pad: CGFloat = 40
let fw = Int(224 * scale), fh = Int((190 + pad) * scale)

func run(_ seconds: Double, seed: UInt64, every: Int, from: Double, _ step: (Animation, Double) -> CGPoint) -> [Pose] {
    let anim = Animation(random: SplitMix64(state: seed))
    var poses: [Pose] = []
    for i in 0..<Int(seconds * 60) {
        let t = Double(i) / 60, now = 1000 + t
        let c = step(anim, t)
        anim.observe(now: now, cursor: c, inputTime: 0, scale: 1, overCat: false)
        let pose = anim.sample(now: now, cursor: c, tailDirection: 1, newPerch: i == 0)
        if t >= from && i % every == 0 { poses.append(pose) }
    }
    return poses
}
var poses: [Pose] = []
for (x, y) in [(-700.0, -360.0), (820, 480), (56, 53), (230, -110), (-110, 230)] { poses.append(Pose(cursor: CGPoint(x: x, y: y))) }
poses += run(40, seed: 3, every: 300, from: 4) { _, _ in CGPoint(x: 330, y: 150) }
poses += run(12, seed: 7, every: 47, from: 1.5) { _, t in
    t < 1 ? CGPoint(x: 330 - 200 * t, y: 150) : CGPoint(x: 300 + 70 * sin(2 * .pi * 5 * t), y: 140 + 20 * sin(2 * .pi * 3 * t))
}
poses += run(16, seed: 5, every: 40, from: 7) { a, t in
    let crab = CGPoint(x: -90, y: 61)
    if t >= 6 && t < 10 { a.dozeForGuest(peekingAt: crab) }
    if t >= 10 { a.attendGuest(at: crab, level: 2) }
    return CGPoint(x: 330, y: 150)
}
var tucked = Pose(cursor: CGPoint(x: 300, y: 100)); tucked.alert = 0; tucked.eyeOpen = 0; tucked.pawTuckLeft = 0.5; tucked.pawTuckRight = 0.6; tucked.tailMotion = 0.3; tucked.earTwitch = 0.7
poses.append(tucked)
var petted = Pose(cursor: CGPoint(x: 60, y: 20)); petted.squint = 1; petted.eyeOpen = 0.07; petted.petSymbolCount = 2; petted.petSymbolAge = 0.6; petted.petIsNote = false
poses.append(petted)
var note = petted; note.petIsNote = true; note.petSymbolCount = 1; note.tailDirection = -1; note.tailWave = 0.8; note.tailWavePhase = 2
poses.append(note)
// Nodding to music moves and turns the head as a whole, awake and in a light sleep.
for (nod, tilt, alert) in [(1.0, 0.0, 1.0), (0.6, 1.0, 1.0), (0.0, -1.0, 1.0), (0.8, -0.6, 0.0)] {
    var groove = Pose(cursor: CGPoint(x: 260, y: 40)); groove.grooveNod = nod; groove.grooveTilt = tilt
    if alert == 0 { groove.alert = 0; groove.eyeOpen = 0; groove.tailMotion = 0.5 }
    poses.append(groove)
}

func json(_ p: Pose) -> [String: Any] {
    ["cursor": ["x": p.cursor.x, "y": p.cursor.y], "swing": p.swing, "curl": p.curl, "eyeOpen": p.eyeOpen,
     "tailDirection": p.tailDirection, "alert": p.alert, "tailMotion": p.tailMotion, "dreamAge": p.dreamAge,
     "dreamCount": p.dreamCount, "hunt": p.hunt, "brace": p.brace, "tailTwitch": p.tailTwitch, "chatter": p.chatter,
     "chatterAge": p.chatterAge, "earTwitch": p.earTwitch, "chatterCode": p.chatterCode, "squint": p.squint,
     "petSymbolAge": p.petSymbolAge, "petSymbolCount": p.petSymbolCount, "pawTuckLeft": p.pawTuckLeft,
     "pawTuckRight": p.pawTuckRight, "tailWave": p.tailWave, "tailWavePhase": p.tailWavePhase, "petIsNote": p.petIsNote,
     "grooveNod": p.grooveNod, "grooveTilt": p.grooveTilt]
}
try! JSONSerialization.data(withJSONObject: poses.map(json)).write(to: URL(fileURLWithPath: "\(out)/poses.json"))

let space = CGColorSpace(name: CGColorSpace.sRGB)!
let g = CGContext(data: nil, width: fw * poses.count, height: fh * skins.count, bitsPerComponent: 8, bytesPerRow: 0,
                  space: space, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
g.translateBy(x: 0, y: CGFloat(fh * skins.count)); g.scaleBy(x: 1, y: -1)
for (r, skin) in skins.enumerated() {
    let spec = BuiltinSkins.spec(skin)
    for (c, pose) in poses.enumerated() {
        g.saveGState()
        g.translateBy(x: CGFloat(c * fw), y: CGFloat(r * fh))
        g.clip(to: CGRect(x: 0, y: 0, width: fw, height: fh))
        g.scaleBy(x: scale, y: scale)
        g.translateBy(x: 0, y: pad)
        CatRenderer.draw(in: g, pose: pose, spec: spec, headroom: 24)
        g.restoreGState()
    }
}
let dest = CGImageDestinationCreateWithURL(URL(fileURLWithPath: "\(out)/ref.png") as CFURL, "public.png" as CFString, 1, nil)!
CGImageDestinationAddImage(dest, g.makeImage()!, nil)
CGImageDestinationFinalize(dest)
print("poses \(poses.count), skins \(skins.count)")
