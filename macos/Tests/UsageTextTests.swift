import Foundation

// The system's permission prompt shows NSAudioCaptureUsageDescription in the Mac's language, from Resources/*.lproj.
func usageTextTests(resources: URL) {
    let folders = ["zh-Hans", "zh-Hant", "en", "ja", "ko", "es", "fr", "ru", "th", "vi", "de", "id", "pt", "tr", "it"]
    check(folders.count == Language.all.count, "usage text: one folder per menu language")
    var seen = Set<String>()
    for folder in folders {
        let url = resources.appendingPathComponent("\(folder).lproj/InfoPlist.strings")
        let table = (try? Data(contentsOf: url))
            .flatMap { try? PropertyListSerialization.propertyList(from: $0, format: nil) as? [String: String] }
        let text = table?["NSAudioCaptureUsageDescription"] ?? ""
        check(text.contains("Spotify") && text.contains("Mac") && (!folder.hasPrefix("zh") || text.contains("网易云") || text.contains("網易雲")),
              "usage text: \(folder) names music players and this Mac")
        seen.insert(text)
    }
    check(seen.count == folders.count, "usage text: every language has its own sentence")
}
