import Foundation

// The cat listens only to music players it knows, each by its bundle ID or a helper process under it.
func musicPlayersTests() {
    for id in ["com.spotify.client", "com.spotify.client.helper", "com.netease.163music", "com.tencent.QQMusicMac",
               "com.soda.music", "com.soda.music.helper", "com.apple.Music"] {
        check(MusicPlayers.matches(id), "music players: listens to \(id)")
    }
    for id in [nil, "", "com.spotify.clientx", "com.spotify", "com.google.Chrome.helper", "com.apple.Safari",
               "us.zoom.xos", "com.apple.MusicX", "com.soda.musicbox"] as [String?] {
        check(!MusicPlayers.matches(id), "music players: doesn't listen to \(id ?? "nil")")
    }
}
