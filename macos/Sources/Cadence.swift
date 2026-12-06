import Foundation

// Full rate whenever something visibly moves, as the Windows build always runs at 60 Hz. A swaying tail at 30 Hz
// looks stepped; only a still, awake cat (blinks and slow gaze) drops to half rate. A sleeping cat's tail keeps
// settling for seconds after it nods off, so the rate drops only once the tail is still and no Zs or twitches show.
func frameInterval(perched: Bool, pose: Pose?, secondsSinceInput: TimeInterval) -> TimeInterval {
    guard perched, let pose else { return 0.25 }
    let busy = secondsSinceInput < 0.8 || pose.hunt > 0 || pose.brace > 0 || pose.chatter > 0 || pose.squint > 0
        || pose.petSymbolCount > 0 || pose.tailMotion > 0 || pose.dreamCount > 0 || pose.earTwitch > 0
    if busy { return 1.0 / 60 }
    // Moving to music alone needs no more than 30 frames a second; the dip on a beat still lands on time.
    return pose.alert > 0 || pose.grooveNod != 0 || pose.grooveTilt != 0 ? 1.0 / 30 : 1.0 / 15
}

// A guest needs a frame drawn at full rate only when its drawing differs from the last one shown: it appeared,
// moved, blinked, faded or left. A still guest leaves the frame rate to the cat.
func guestChanged(_ guest: EncounterRuntime.Guest?, shown: EncounterRuntime.Guest?) -> Bool {
    guest != shown
}

// A peek opens a sleeping cat's eyes without making it alert, so the cat's own cadence and rest check miss it.
func eyesChanged(_ pose: Pose, shown: Pose?) -> Bool {
    pose.eyeOpen != shown?.eyeOpen
}

// A dozing cat's tail and Zs drift a fraction of a pixel per frame, and drawing each frame was most of its cost. A
// frame where only they changed is drawn once they have moved a pixel since the last one shown; a new Z, or any
// other change, is drawn at once.
func ambientRedrawNeeded(from shown: Pose, to pose: Pose, spec: SkinSpec, pixelScale: CGFloat) -> Bool {
    func still(_ p: Pose) -> Pose {
        var p = p
        p.swing = 0
        p.curl = 0
        p.tailDirection = 0
        p.tailMotion = 0
        p.tailTwitch = 0
        p.tailWave = 0
        p.tailWavePhase = 0
        p.dreamAge = 0
        return p
    }
    if still(shown) != still(pose) { return true }
    return CatRenderer.ambientMovement(from: shown, to: pose, spec: spec) * pixelScale >= 1
}
