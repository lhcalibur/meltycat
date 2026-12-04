import CoreGraphics
import Foundation

private let sample: [String: Any] = [
    "format": "meltycat-encounter",
    "formatVersion": 1,
    "id": "my-ball",
    "version": "0.1.0",
    "name": ["en": "Paper Ball", "zh-CN": "纸团"],
    "description": ["en": "A crumpled page drops in when you trash a file."],
    "author": "MeltyCat",
    "trigger": ["event": "trash"],
    "assets": [[
        "id": "ball", "width": 20, "height": 20,
        "shapes": [["path": "M0 0 L20 0 L20 20 L0 20 Z", "fill": "#F2EFE6", "stroke": "#9A9384", "lineWidth": 1]],
    ]],
    "choreography": [
        "style": "scripted",
        "sequence": [
            ["at": 0.5, "asset": "ball", "x": 40, "y": -20],
            ["at": 1.5, "asset": "ball", "x": 40, "y": 20, "rotation": 90, "ease": "in"],
            ["at": 1.5, "cat": "attend", "level": 2],
            ["at": 2.5, "asset": "ball", "x": -60, "y": 60, "rotation": -270, "opacity": 0],
            ["at": 3.0, "cat": "release"],
        ],
    ],
]

private func data(_ json: [String: Any]) -> Data { try! JSONSerialization.data(withJSONObject: json) }

private func edited(_ change: (inout [String: Any]) -> Void) -> Data {
    var json = sample
    change(&json)
    return data(json)
}

private func refused(_ data: Data, _ label: String, mentioning word: String? = nil) {
    do {
        _ = try EncounterSpec.parse(data)
        check(false, "scripted: \(label) is refused")
    } catch {
        if let word { check("\(error)".contains(word), "scripted: \(label) names \(word), got \(error)") }
    }
}

private func sequence(_ change: (inout [[String: Any]]) -> Void) -> Data {
    edited { json in
        var moves = json["choreography"] as! [String: Any]
        var list = moves["sequence"] as! [[String: Any]]
        change(&list)
        moves["sequence"] = list
        json["choreography"] = moves
    }
}

func scriptedTests() {
    guard let spec = try? EncounterSpec.parse(data(sample)) else {
        check(false, "scripted: the sample parses")
        return
    }
    check(spec.id == "my-ball" && spec.version == "0.1.0" && spec.author == "MeltyCat", "scripted: metadata")
    check(spec.trigger == .trash, "scripted: trash event trigger")
    check(spec.name(for: "zh-CN") == "纸团" && spec.name(for: "ja") == "Paper Ball", "scripted: name falls back to en")
    check(spec.asset?.id == "ball" && spec.asset?.shapes.count == 1, "scripted: one asset with its shape")
    check(spec.keys.count == 3 && spec.cues.count == 2 && spec.duration == 3.0, "scripted: keys, cues and duration")

    refused(edited { $0["formatVersion"] = 2 }, "a newer format version", mentioning: "newer")
    refused(edited { $0["format"] = "meltycat-scene" }, "another format")
    refused(edited { $0["id"] = "crab" }, "the built-in crab's id", mentioning: "built-in")
    refused(edited { $0["id"] = "paper-ball" }, "the built-in Paper Ball's id", mentioning: "built-in")
    check((try? EncounterSpec.parse(edited { $0["id"] = "paper-ball" }, builtIn: true)) != nil,
          "scripted: a built-in file may use its own id")
    refused(edited { $0["id"] = "Paper Ball" }, "an id with spaces", mentioning: "id")
    refused(edited { $0["trigger"] = ["event": "music"] }, "an unsupported trigger", mentioning: "trigger")
    refused(edited { json in
        var moves = json["choreography"] as! [String: Any]
        moves["style"] = "wait-and-go"
        json["choreography"] = moves
    }, "a style this version doesn't play", mentioning: "style")
    refused(sequence { $0[1]["at"] = 0.2 }, "time running backwards", mentioning: "order")
    refused(sequence { $0[0]["asset"] = "cloud" }, "a key for an unknown asset", mentioning: "asset")
    refused(sequence { $0[2]["level"] = 3 }, "an attention level past 2", mentioning: "level")
    refused(sequence { $0[4]["cat"] = "dance" }, "a cat action outside the menu", mentioning: "cat")
    refused(sequence { $0[0]["x"] = 5000 }, "a key far off the stage", mentioning: "x")
    refused(sequence { $0[1]["rotation"] = 4000 }, "more than ten turns", mentioning: "rotation")
    refused(sequence { $0[1]["rotation"] = "90" }, "a rotation that isn't a number", mentioning: "rotation")
    refused(sequence { $0[3]["at"] = 120 }, "a sequence longer than the limit", mentioning: "at")
    refused(edited { json in
        var assets = json["assets"] as! [[String: Any]]
        assets.append(assets[0])
        json["assets"] = assets
    }, "a second asset", mentioning: "assets")
    refused(edited { $0["padding"] = String(repeating: "x", count: EncounterMetadata.maxBytes) }, "an oversized file",
            mentioning: "large")

    if let catOnly = try? EncounterSpec.parse(edited { json in
        json["assets"] = nil
        json["choreography"] = ["style": "scripted", "sequence": [["at": 0, "cat": "peek"], ["at": 2, "cat": "release"]]]
    }) {
        check(catOnly.asset == nil && catOnly.duration == 2, "scripted: an encounter may have no asset")
    } else {
        check(false, "scripted: an encounter with only cat cues parses")
    }

    playerTests(spec)
    libraryTests()
    trashCountTests()
}

private func playerTests(_ spec: EncounterSpec) {
    var player = ScriptedPlayer(spec)
    var frame = player.advance(dt: 0.25)
    check(frame.asset == nil && frame.ask == nil, "player: nothing shows before the first key")
    frame = player.advance(dt: 0.25)
    check(frame.asset?.center == CGPoint(x: 40, y: -20) && frame.asset?.opacity == 1 && frame.asset?.rotation == 0,
          "player: the first key, unturned")
    frame = player.advance(dt: 0.5)
    check(frame.asset.map { $0.center.y < 0 } ?? false, "player: an eased-in fall is still in its upper half midway")
    frame = player.advance(dt: 0.5)
    check(frame.asset?.center == CGPoint(x: 40, y: 20) && frame.ask == .attend(2), "player: the landing and its cue")
    frame = player.advance(dt: 0.5)
    check(frame.asset?.center == CGPoint(x: -10, y: 40) && frame.asset?.opacity == 0.5 && frame.ask == .attend(2),
          "player: linear roll midway, the cue still held")
    check(frame.asset?.rotation == -90, "player: rotation turns with the same ease, midway")
    frame = player.advance(dt: 1.0)
    check(frame.asset?.opacity == 0 && frame.ask == nil && player.finished, "player: released and finished")
    let reach = (20 * 2.0.squareRoot()) / 2
    check(abs(player.extent - (60 + reach + 2)) < 0.001, "player: a turning asset's stage reaches half its diagonal left")
    check(abs(player.rise - (20 + reach)) < 0.001, "player: and half its diagonal up")
    if let still = try? EncounterSpec.parse(sequence { list in
        for i in list.indices { list[i]["rotation"] = nil }
    }) {
        let player = ScriptedPlayer(still)
        check(player.extent == 72 && player.rise == 30, "player: an unturned asset's stage reaches half its size")
    }
}

private func libraryTests() {
    let folder = FileManager.default.temporaryDirectory.appendingPathComponent("meltycat-library-\(UUID().uuidString)")
    defer { try? FileManager.default.removeItem(at: folder) }
    let library = EncounterLibrary(directory: folder)
    check(library.list().isEmpty, "library: empty at first")
    check((try? library.install(data(sample))) == .added, "library: a new work is added")
    check(library.list().map(\.id) == ["my-ball"], "library: lists the work")
    check(library.existing(data(sample)) == "my-ball", "library: knows an import would update")
    let renamed = edited { $0["version"] = "0.2.0" }
    check((try? library.install(renamed)) == .updated, "library: the same id updates")
    check(library.list().first?.version == "0.2.0", "library: the update replaced the file")
    check((try? library.install(edited { $0["formatVersion"] = 2 })) == nil, "library: an invalid file is refused")
    check(library.list().first?.version == "0.2.0", "library: a refused file leaves the work untouched")
    check(FileManager.default.fileExists(atPath: folder.appendingPathComponent("my-ball.meltyencounter").path),
          "library: stored as <id>.meltyencounter")
    try? Data("{".utf8).write(to: folder.appendingPathComponent("broken.meltyencounter"))
    try? edited { $0["id"] = "other" }.write(to: folder.appendingPathComponent("misnamed.meltyencounter"))
    try? data(sample).write(to: folder.appendingPathComponent("my-ball.json"))
    check(library.list().count == 1, "library: unreadable, misnamed and other files are skipped")
    check(FileManager.default.fileExists(atPath: folder.appendingPathComponent("broken.meltyencounter").path),
          "library: skipped files are left alone")
    library.remove("my-ball")
    check(library.list().isEmpty, "library: removed")
}

private func trashCountTests() {
    var trash = TrashCount()
    check(!trash.update(3), "trash: the first count is only a baseline")
    check(trash.update(4), "trash: one more item fires")
    check(!trash.update(4), "trash: the same count is quiet")
    check(trash.update(7), "trash: a batch fires once")
    check(!trash.update(0), "trash: emptying is quiet")
    check(!trash.update(nil), "trash: an unreadable count is quiet")
    check(trash.update(1), "trash: counting goes on after emptying")
    check(!trash.update(0) && !trash.update(nil) && trash.update(1), "trash: an unreadable count keeps the last baseline")
}
