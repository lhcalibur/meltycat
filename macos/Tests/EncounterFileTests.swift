import CoreGraphics
import Foundation

// The shared files of encounters/CONTRACT.md 3.8, and the two built-in Encounter files.
func encounterFileTests(_ encounters: URL) {
    let files = encounters.appendingPathComponent("files")
    func entries(_ folder: String) -> [URL] {
        let url = files.appendingPathComponent(folder)
        let names = (try? FileManager.default.contentsOfDirectory(atPath: url.path)) ?? []
        return names.sorted().map { url.appendingPathComponent($0) }
    }
    func read(_ url: URL) -> Data { (try? Data(contentsOf: url)) ?? Data() }

    let accepted = entries("accept").filter { $0.pathExtension == "meltyencounter" }
    check(accepted.count >= 3, "files: accept/ has files")
    for url in accepted {
        do { _ = try EncounterSpec.parse(read(url)) } catch {
            check(false, "files: \(url.lastPathComponent) loads, got \(error)")
        }
    }

    let expected = (try? JSONSerialization.jsonObject(with: read(files.appendingPathComponent("refuse.json"))))
        .flatMap { ($0 as? [String: Any])?["fields"] as? [String: String] } ?? [:]
    let refused = entries("refuse").filter { $0.pathExtension == "meltyencounter" }
    check(!refused.isEmpty && refused.count == expected.count, "files: refuse.json lists every refused file")
    for url in refused {
        let name = url.deletingPathExtension().lastPathComponent
        guard let field = expected[name] else {
            check(false, "files: refuse.json has \(name)")
            continue
        }
        do {
            _ = try EncounterSpec.parse(read(url))
            check(false, "files: \(name) is refused")
        } catch {
            let message = "\(error)"
            check(field.isEmpty || message.hasPrefix(field + ":"), "files: \(name) names \(field), got \"\(message)\"")
        }
    }

    let ballURL = encounters.appendingPathComponent("paper-ball/paper-ball.meltyencounter")
    let ball = try? EncounterSpec.parse(read(ballURL), builtIn: true)
    check(ball?.id == "paper-ball" && ball?.trigger == .trash, "built-in: the Paper Ball loads")
    check(ball?.names.count == 15 && ball?.descriptions.count == 15, "built-in: the Paper Ball has 15 languages")
    do {
        _ = try EncounterSpec.parse(read(ballURL))
        check(false, "built-in: the Paper Ball can't be imported over")
    } catch {
        check("\(error)".hasPrefix("id:"), "built-in: importing paper-ball names id, got \(error)")
    }

    let crabURL = encounters.appendingPathComponent("crab/crab.meltyencounter")
    let crab = try? SneakSpec.parse(read(crabURL))
    check(crab?.metadata.id == "crab" && crab?.look == "crab", "built-in: the Crab loads")
    check(crab?.metadata.names.count == 15 && crab?.metadata.name(for: "zh-CN") == "螃蟹",
          "built-in: the Crab has its 15 names")
    check(crab?.trigger.idle != nil && crab?.trigger.sources == ["claude-code", "codex"],
          "built-in: the Crab keeps its trigger")
    check((try? EncounterSpec.parse(read(crabURL))) == nil, "built-in: the Crab is not a Scripted file")

    for url in entries("timelines").filter({ $0.pathExtension == "json" }) {
        let name = url.lastPathComponent
        guard let timeline = (try? JSONSerialization.jsonObject(with: read(url))) as? [String: Any],
              let file = timeline["file"] as? String, let samples = timeline["samples"] as? [[String: Any]] else {
            check(false, "timelines: \(name) reads")
            continue
        }
        let target = url.deletingLastPathComponent().appendingPathComponent(file).standardized
        guard let spec = try? EncounterSpec.parse(read(target), builtIn: true) else {
            check(false, "timelines: \(name) names a file that loads")
            continue
        }
        check(abs(spec.duration - ((timeline["duration"] as? NSNumber)?.doubleValue ?? -1)) < 1e-9,
              "timelines: \(name) duration")
        for sample in samples {
            let t = (sample["t"] as? NSNumber)?.doubleValue ?? -1
            var player = ScriptedPlayer(spec)
            let frame = player.advance(dt: t)
            let at = "timelines: \(name) at \(t)"
            if sample["ended"] as? Bool == true {
                check(player.finished, "\(at) has ended")
                continue
            }
            check(!player.finished, "\(at) still plays")
            if let asset = sample["asset"] as? [String: NSNumber] {
                guard let shown = frame.asset else {
                    check(false, "\(at) shows the asset")
                    continue
                }
                let x = asset["x"]?.doubleValue ?? .nan, y = asset["y"]?.doubleValue ?? .nan
                let opacity = asset["opacity"]?.doubleValue ?? .nan, rotation = asset["rotation"]?.doubleValue ?? 0
                check(abs(Double(shown.center.x) - x) < 0.01 && abs(Double(shown.center.y) - y) < 0.01
                      && abs(Double(shown.opacity) - opacity) < 0.01 && abs(Double(shown.rotation) - rotation) < 0.01,
                      "\(at): asset at (\(x), \(y), \(opacity), \(rotation)°), got \(shown)")
            } else {
                check(frame.asset == nil, "\(at) shows no asset")
            }
            let cue: String? = switch frame.ask {
            case nil: nil
            case .doze?: "doze"
            case .peek?: "peek"
            case .attend(let level)?: "attend \(level)"
            }
            check(cue == sample["cat"] as? String, "\(at): cat \(String(describing: sample["cat"])), got \(String(describing: cue))")
        }
    }
}
