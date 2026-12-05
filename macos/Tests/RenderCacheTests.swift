import CoreGraphics
import Foundation

// The cat drawn through its cached body and head must look as drawn directly, at the screen's pixel scale and at
// any sub-pixel offset, and must reuse the cached parts while only the tail, Zs or hearts change.
func renderCacheTests() {
    let pixelScale: CGFloat = 2
    let offset = CGPoint(x: 37.3, y: 21.7)
    let catOrigin = CGPoint(x: 37.3, y: 21.7 + CGFloat(CatGeometry.topPadding) * 2)
    let width = Int((CGFloat(CatGeometry.width) * pixelScale + 80).rounded())
    let height = Int((CGFloat(CatGeometry.height + CatGeometry.topPadding) * pixelScale + 80).rounded())
    let headroom = CGFloat(CatGeometry.topPadding)

    func frame(_ draw: (CGContext) -> Void) -> [UInt8] {
        let g = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: width * 4,
                          space: CGColorSpace(name: CGColorSpace.sRGB)!,
                          bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        g.translateBy(x: 0, y: CGFloat(height))
        g.scaleBy(x: 1, y: -1)
        g.translateBy(x: offset.x, y: offset.y + headroom * pixelScale)
        g.scaleBy(x: pixelScale, y: pixelScale)
        draw(g)
        return Array(UnsafeBufferPointer(start: g.data!.assumingMemoryBound(to: UInt8.self), count: width * height * 4))
    }

    var d = Driver(seed: 47)
    var poses: [Pose] = d.still(2)
    poses += d.jiggle(3)
    poses += d.still(8)
    poses += d.stroke(4)
    poses += d.still(3)
    poses += d.shake(2)
    poses += d.still(40)
    let sampled = poses.enumerated().filter { $0.offset % 23 == 0 }.map(\.element)

    for skin in [Skin.black, .liHua, .ragdoll] {
        let spec = BuiltinSkins.spec(skin)
        let cache = CatRenderer.Layers(pixelScale: pixelScale, offset: catOrigin)
        var worst = 0, differing = 0
        for pose in sampled {
            let direct = frame { CatRenderer.draw(in: $0, pose: pose, spec: spec, headroom: headroom) }
            let cached = frame { CatRenderer.draw(in: $0, pose: pose, spec: spec, headroom: headroom, layers: cache) }
            for i in direct.indices {
                let diff = abs(Int(direct[i]) - Int(cached[i]))
                worst = max(worst, diff)
                if diff > 2 { differing += 1 }
            }
        }
        check(worst <= 6 && differing < 4 * sampled.count,
              "cache: \(skin) looks as drawn directly (worst \(worst), \(differing) channels over 2 in \(sampled.count) frames)")
    }

    let spec = BuiltinSkins.spec(.liHua)
    let cache = CatRenderer.Layers(pixelScale: pixelScale, offset: catOrigin)
    var dozing = Driver(seed: 53)
    var still = dozing.still(12).last!
    _ = frame { CatRenderer.draw(in: $0, pose: still, spec: spec, headroom: headroom, layers: cache) }
    let renders = cache.renders
    for phase in 0..<10 {
        still.tailWave = 0.5
        still.tailWavePhase = CGFloat(phase) * 0.3
        still.dreamCount = phase % 3
        still.dreamAge = CGFloat(phase) * 0.1
        _ = frame { CatRenderer.draw(in: $0, pose: still, spec: spec, headroom: headroom, layers: cache) }
    }
    check(cache.renders == renders, "cache: a swaying tail and floating Zs redraw neither body nor head")
    still.eyeOpen = 0.6
    _ = frame { CatRenderer.draw(in: $0, pose: still, spec: spec, headroom: headroom, layers: cache) }
    check(cache.renders.head == renders.head + 1 && cache.renders.body == renders.body,
          "cache: opening the eyes redraws the head alone")
    still.brace = 0.5
    _ = frame { CatRenderer.draw(in: $0, pose: still, spec: spec, headroom: headroom, layers: cache) }
    check(cache.renders.body == renders.body + 1, "cache: bracing redraws the body")
}
