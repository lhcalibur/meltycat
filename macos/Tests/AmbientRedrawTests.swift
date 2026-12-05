import CoreGraphics
import Foundation

// A dozing cat's tail and Zs drift a fraction of a pixel per frame; a frame is drawn once they have moved a pixel.
func ambientRedrawTests() {
    let spec = BuiltinSkins.spec(.liHua)
    var dozing = Driver(seed: 61)
    var base = dozing.still(12).last!
    base.tailWave = 0.5

    check(!ambientRedrawNeeded(from: base, to: base, spec: spec, pixelScale: 2), "ambient: nothing moved, nothing drawn")
    var drifted = base
    drifted.tailWavePhase = base.tailWavePhase + 0.002
    check(!ambientRedrawNeeded(from: base, to: drifted, spec: spec, pixelScale: 2), "ambient: a sub-pixel drift waits")
    drifted.tailWavePhase = base.tailWavePhase + 0.6
    check(ambientRedrawNeeded(from: base, to: drifted, spec: spec, pixelScale: 2), "ambient: a pixel's sway is drawn")
    var dream = base
    dream.dreamCount = base.dreamCount + 1
    check(ambientRedrawNeeded(from: base, to: dream, spec: spec, pixelScale: 2), "ambient: a new Z is drawn at once")
    var blink = base
    blink.eyeOpen = base.eyeOpen + 0.01
    check(ambientRedrawNeeded(from: base, to: blink, spec: spec, pixelScale: 2), "ambient: anything else is drawn at once")

    // The first light sleep, frame by frame as the app's 60-Hz link sees it.
    for skin in [Skin.liHua, .ragdoll] {
        let spec = BuiltinSkins.spec(skin)
        var d = Driver(seed: 67)
        let poses = d.still(34).dropFirst(8 * 60)
        var shown = poses.first!
        var drawn = 0, worst: CGFloat = 0
        for pose in poses.dropFirst() where ambientRedrawNeeded(from: shown, to: pose, spec: spec, pixelScale: 2) {
            worst = max(worst, CatRenderer.ambientMovement(from: shown, to: pose, spec: spec) * 2)
            shown = pose
            drawn += 1
        }
        check(drawn * 2 < poses.count, "ambient: \(skin) dozing draws under half its frames (\(drawn) of \(poses.count))")
        check(worst < 2.4, "ambient: \(skin) never jumps more than a step (\(worst) px)")
    }
}
