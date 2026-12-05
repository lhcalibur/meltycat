#include "../src/music.cpp"

#include <iostream>

int main() {
    using namespace std::chrono_literals;
    const auto now = music::Clock::time_point{} + 30s;
    const music::Snapshot quiet;
    const music::Snapshot failed{now, {}, true};
    const music::Snapshot sounded{now, now - 100ms, false};
    const auto nod = music::HeadMotion(sounded, now, false);
    const auto reduced = music::HeadMotion(sounded, now, true);
    const auto paused = music::HeadMotion(sounded, now + 1s, false);
    if (music::SupportsBuild(19045) || !music::SupportsBuild(20348) || !music::SupportsBuild(22000) ||
        quiet.Present(now) || failed.Present(now) || !sounded.Present(now + 4999ms) ||
        sounded.Present(now + 5s) || nod.y <= 0 || reduced.x != 0 || reduced.y != 0 ||
        paused.x != 0 || paused.y != 0) return 1;
    std::cout << "PASS music build gate, failure and silence, five-second presence, reduced motion and nod\n";

    music::Tracker tracker;
    music::Snapshot stream;
    std::array<short, 882> packet{};
    for (int i = 0; i < 30; ++i)
        tracker.Consume(packet.data(), 441, now + i * 10ms, now + i * 10ms, stream);
    if (stream.heardAt || stream.beatAt) return 1;
    packet.fill(2048);
    for (int i = 30; i < 38; ++i)
        tracker.Consume(packet.data(), 441, now + i * 10ms, now + i * 10ms, stream);
    if (stream.heardAt) return 1;
    for (int i = 38; i < 48; ++i)
        tracker.Consume(packet.data(), 441, now + i * 10ms, now + i * 10ms, stream);
    if (!stream.Present(now + 470ms)) return 1;
    for (int i = 48; i < 90; ++i)
        tracker.Consume(nullptr, 441, now + i * 10ms, now + i * 10ms, stream);
    if (stream.heardAt != now + 470ms || stream.Present(now + 5470ms)) return 1;
    std::cout << "PASS zero PCM stays absent, signal is confirmed after a debounce, and silence cannot renew presence\n";
    return 0;
}
