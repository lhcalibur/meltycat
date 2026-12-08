import CoreGraphics
import Foundation

func domeTests() {
    func skin(_ extra: String) -> SkinSpec? {
        let dot = ##""part": "head", "space": "head", "color": "#FF0000", "path": "M -2 -32 L 2 -32 L 2 -28 L -2 -28 Z""##
        let json = ##"{"formatVersion": 1, "name": "Dome", "body": "shorthair", "palette": {"coat": "#202020", "iris": "#00FF00"}, "accessories": [{"## + dot + extra + "}]}"
        return try? SkinSpec.parse(Data(json.utf8))
    }
    func redX(_ spec: SkinSpec, _ pose: Pose) -> Double {
        let pixels = render(pose, spec: spec)
        var sum = 0.0, count = 0.0
        for y in 0..<CatGeometry.height {
            for x in 0..<CatGeometry.width {
                let i = (y * CatGeometry.width + x) * 4
                if pixels[i] > 200 && pixels[i + 1] < 60 { sum += Double(x); count += 1 }
            }
        }
        return count > 0 ? sum / count : .nan
    }
    let right = Pose(cursor: CGPoint(x: CatRenderer.faceCenter.x + 400, y: CatRenderer.faceCenter.y))
    let dome = #", "dome": {"center": [0, -30], "radius": [20, 10], "height": 20}"#
    guard let flat = skin(""), let domed = skin(dome) else {
        check(false, "parses a head accessory with a dome")
        return
    }
    let flatShift: Double = redX(flat, right) - redX(flat, .awake)
    let domedShift: Double = redX(domed, right) - redX(domed, .awake)
    check(domedShift - flatShift > 3.0, "the top of a dome turns further than a flat accessory (\(flatShift) vs \(domedShift))")

    let rim = #", "dome": {"center": [20, -30], "radius": [4, 4], "height": 20}"#
    if let atRim = skin(rim) {
        let rimShift: Double = redX(atRim, right) - redX(atRim, .awake)
        check(Swift.abs(rimShift - flatShift) < 1.5, "a point at the dome's edge turns like a flat one")
    }
    check(skin(#", "dome": {"center": [0, -30], "radius": [0, 10], "height": 20}"#) == nil, "a dome needs a size")

    // With no depth given, a head accessory lies on the head's curved front, so it turns with the face beneath it.
    func dotShift(_ x: Int, _ y: Int, _ extra: String) -> Double {
        let path = "M \(x - 2) \(y - 2) L \(x + 2) \(y - 2) L \(x + 2) \(y + 2) L \(x - 2) \(y + 2) Z"
        let json = ##"{"formatVersion": 1, "name": "Dot", "body": "shorthair", "palette": {"coat": "#202020", "iris": "#202020"}, "accessories": [{"part": "head", "space": "head", "color": "#FF0000", "path": ""## + path + "\"" + extra + "}]}"
        guard let spec = try? SkinSpec.parse(Data(json.utf8)) else { return .nan }
        return redX(spec, right) - redX(spec, .awake)
    }
    let onEye = dotShift(14, -1, ""), eyeDepth = dotShift(14, -1, #", "depth": 14"#)
    check(Swift.abs(onEye - eyeDepth) < 1, "an accessory by the eye turns with the eye (\(onEye) vs \(eyeDepth))")
    let aboveSkull = dotShift(0, -44, ""), flatAbove = dotShift(0, -44, #", "depth": 0"#)
    check(Swift.abs(aboveSkull - flatAbove) < 1, "an accessory above the skull stays behind the face's turn")

    // A hat with a dome moves up and down as one piece, at the depth where it sits on the head. So bands stacked
    // down it stay joined when the cat looks down, and it doesn't lift off the skull when the cat looks up.
    func redY(_ spec: SkinSpec, _ pose: Pose) -> Double {
        let pixels = render(pose, spec: spec)
        var sum = 0.0, count = 0.0
        for y in 0..<CatGeometry.height {
            for x in 0..<CatGeometry.width {
                let i = (y * CatGeometry.width + x) * 4
                if pixels[i] > 200 && pixels[i + 1] < 60 { sum += Double(y); count += 1 }
            }
        }
        return count > 0 ? sum / count : .nan
    }
    func dotMove(_ y: Int, _ extra: String, _ pose: Pose) -> Double? {
        let path = "M 2 \(y - 2) L 6 \(y - 2) L 6 \(y + 2) L 2 \(y + 2) Z"
        let json = ##"{"formatVersion": 1, "name": "Dot", "body": "shorthair", "palette": {"coat": "#202020", "iris": "#202020"}, "accessories": [{"part": "head", "space": "head", "color": "#FF0000", "path": ""## + path + "\"" + extra + "}]}"
        guard let spec = try? SkinSpec.parse(Data(json.utf8)) else { return nil }
        return redY(spec, pose) - redY(spec, .awake)
    }
    let down = Pose(cursor: CGPoint(x: CatRenderer.faceCenter.x, y: CatRenderer.faceCenter.y + 400))
    let up = Pose(cursor: CGPoint(x: CatRenderer.faceCenter.x, y: CatRenderer.faceCenter.y - 400))
    let hat = #", "dome": {"center": [2, -27], "radius": [42, 19], "height": 10}"#
    if let high = dotMove(-34, hat, down), let low = dotMove(-22, hat, down) {
        check(low <= high + 0.1 && high - low < 1, "a hat's brim never pulls away below its crown (\(high) vs \(low))")
    }
    if let lift = dotMove(-24, hat, up), let flat = dotMove(-24, #", "depth": 0"#, up) {
        check(flat - lift < 1.5, "a hat lifts off the skull by less than its overlap when the cat looks up (\(lift) vs \(flat))")
    }
    // A dome with its own base turns and tips as one rigid piece on that base: its brim on the forehead and its crown
    // above the skull move alike, as a dot at that depth does, so stacked bands and small crowns keep their shape.
    let rigid = #", "dome": {"center": [2, -30], "radius": [40, 30], "height": 0, "base": 8}"#, eight = #", "depth": 8"#
    for y in [-20, -44] {
        let turn = dotShift(4, y, rigid), atBase = dotShift(4, y, eight)
        check(Swift.abs(turn - atBase) < 1, "a dome with a base turns at that depth at y \(y) (\(turn) vs \(atBase))")
        if let tip = dotMove(y, rigid, down), let baseTip = dotMove(y, eight, down) {
            check(Swift.abs(tip - baseTip) < 1, "a dome with a base tips at that depth at y \(y) (\(tip) vs \(baseTip))")
        }
    }
}

