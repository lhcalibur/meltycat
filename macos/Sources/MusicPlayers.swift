// The music players the cat listens to, by bundle ID; a helper process under one (Electron apps play sound from
// "<id>.helper") counts as the player. Bundle IDs come from the apps themselves or their Homebrew casks, not guesses.
enum MusicPlayers {
    static let bundleIDs = [
        "com.spotify.client",
        "com.apple.Music",
        "com.netease.163music", // NetEase Cloud Music
        "com.tencent.QQMusicMac", // QQ Music
        "com.soda.music", // Soda Music
    ]

    static func matches(_ bundleID: String?) -> Bool {
        guard let id = bundleID else { return false }
        return bundleIDs.contains { id == $0 || id.hasPrefix($0 + ".") }
    }
}
