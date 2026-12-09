import CoreGraphics
import Foundation

// The shared accessory test skins in tests/skins are read and drawn the same way on every platform.
func accessoryTests() {
    // An accessory from the Skins page is not a skin: the skin window says where it goes instead of a parse error.
    let item = ##"{"name": "Star clip", "slot": "face", "roles": {"main": "#F0C24B"}, "shapes": [{"c": "main", "d": "M 0 0 L 4 0 L 4 4 Z"}]}"##
    check(SkinSpec.isAccessoryItem(Data(item.utf8)), "an accessory item is recognised")
    let skin = try? Data(contentsOf: BuiltinSkins.directory!.appendingPathComponent("li-hua.meltycat"))
    check(skin.map { !SkinSpec.isAccessoryItem($0) } ?? false, "a skin is not an accessory item")
    check(!SkinSpec.isAccessoryItem(Data("not json".utf8)), "text is not an accessory item")
    check(!SkinSpec.isAccessoryItem(Data(#"{"format": "meltycat-skin", "slot": "face", "shapes": []}"#.utf8)),
          "something that says it is a skin is read as a skin")

    let folder = BuiltinSkins.directory!.deletingLastPathComponent().appendingPathComponent("tests/skins")
    let files = (try? FileManager.default.contentsOfDirectory(at: folder, includingPropertiesForKeys: nil)) ?? []
    let skins = files.filter { $0.pathExtension == "meltycat" }
    check(skins.count >= 4, "the accessory test skins are found")
    for file in skins {
        let name = file.lastPathComponent
        guard let data = try? Data(contentsOf: file),
              let raw = (try? JSONSerialization.jsonObject(with: data)) as? [String: Any],
              let items = raw["accessories"] as? [[String: Any]] else {
            check(false, "\(name) is a skin with accessories")
            continue
        }
        guard let spec = try? SkinSpec.parse(data) else {
            check(false, "\(name) parses")
            continue
        }
        check(spec.accessories.count == items.count, "\(name): every accessory is read")
        for (i, (item, read)) in zip(items, spec.accessories).enumerated() {
            check(read.front == ((item["layer"] as? String) != "back"), "\(name) accessories[\(i)]: layer")
            if item["part"] as? String == "tail" {
                let at = min(max((item["at"] as? Double) ?? 20, 0), 24)
                check(read.at == CGFloat(at), "\(name) accessories[\(i)]: tied at its segment")
            }
            if item["part"] as? String == "head" {
                check(read.mark.onHead == (item["depth"] == nil), "\(name) accessories[\(i)]: lies on the head unless it has a depth")
            }
            if let dome = item["dome"] as? [String: Any] {
                check(read.mark.dome?.base.map(Double.init) == dome["base"] as? Double, "\(name) accessories[\(i)]: dome base")
            }
        }
        var bare = spec
        bare.accessories = []
        check(render(.awake, spec: spec) != render(.awake, spec: bare), "\(name): its accessories are drawn")
        check(trayIcon(spec) == trayIcon(bare), "\(name): the menu bar icon is the bare head")
    }

    func parses(_ accessory: String) -> SkinSpec? {
        let json = ##"{"formatVersion": 1, "name": "T", "body": "shorthair", "palette": {"coat": "#202020", "iris": "#00FF00"}, "accessories": [{"color": "#FF0000", "path": "M 0 0 L 4 0 L 4 4 Z", "##
            + accessory + "}]}"
        return try? SkinSpec.parse(Data(json.utf8))
    }
    check(parses(#""part": "ear", "space": "ear""#) == nil, "an accessory can't go on the ear")
    check(parses(#""part": "head", "space": "head", "layer": "middle""#) == nil, "an unknown layer is rejected")
    check(parses(#""part": "body", "space": "body", "dome": {"center": [0, 0], "radius": [4, 4], "height": 2}"#) == nil,
          "a dome only goes on the head")
    check(parses(#""part": "tail", "space": "tail""#)?.accessories.first?.at == 20,
          "a tail accessory on a shorthair is tied at segment 20 by default")
}

private func trayIcon(_ spec: SkinSpec) -> [UInt8] {
    let size = 44
    let context = CGContext(data: nil, width: size, height: size, bitsPerComponent: 8, bytesPerRow: size * 4,
                            space: CGColorSpace(name: CGColorSpace.sRGB)!,
                            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    context.scaleBy(x: 2, y: 2)
    CatRenderer.drawTrayIcon(in: context, spec: spec)
    let bytes = context.data!.assumingMemoryBound(to: UInt8.self)
    return Array(UnsafeBufferPointer(start: bytes, count: size * size * 4))
}
