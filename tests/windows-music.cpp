#include "../src/music.cpp"

#include <iostream>
#include <vector>

int main() {
    using namespace std::chrono_literals;
    const auto now = music::Clock::time_point{} + 30s;
    const music::Snapshot quiet;
    const music::Snapshot failed{now, {}, music::CaptureStatus::Unavailable};
    const music::Snapshot sounded{now, now - 100ms};
    const auto nod = music::HeadMotion(sounded, now, false);
    const auto reduced = music::HeadMotion(sounded, now, true);
    const auto paused = music::HeadMotion(sounded, now + 1s, false);
    if (music::SupportsBuild(19045) || !music::SupportsBuild(20348) || !music::SupportsBuild(22000) ||
        quiet.Present(now) || failed.Present(now) || !sounded.Present(now + 4999ms) ||
        sounded.Present(now + 5s) || nod.y <= 0 || reduced.x != 0 || reduced.y != 0 ||
        paused.x != 0 || paused.y != 0) return 1;
    std::cout << "PASS music build gate, failure and silence, five-second presence, reduced motion and nod\n";

    music::Tracker tracker;
    music::Snapshot stream{{}, {}, music::CaptureStatus::SpotifyInaudible};
    std::array<short, 882> packet{};
    for (int i = 0; i < 30; ++i)
        tracker.Consume(packet.data(), 441, now + i * 10ms, now + i * 10ms, stream);
    if (stream.heardAt || stream.beatAt || stream.status != music::CaptureStatus::SpotifyInaudible) return 1;
    packet.fill(2048);
    for (int i = 30; i < 38; ++i)
        tracker.Consume(packet.data(), 441, now + i * 10ms, now + i * 10ms, stream);
    if (stream.heardAt || stream.status != music::CaptureStatus::SpotifyInaudible) return 1;
    for (int i = 38; i < 48; ++i)
        tracker.Consume(packet.data(), 441, now + i * 10ms, now + i * 10ms, stream);
    if (!stream.Present(now + 470ms)) return 1;
    for (int i = 48; i < 90; ++i)
        tracker.Consume(nullptr, 441, now + i * 10ms, now + i * 10ms, stream);
    if (stream.heardAt != now + 470ms || stream.Present(now + 5470ms)) return 1;
    std::cout << "PASS zero PCM stays absent, signal is confirmed after a debounce, and silence cannot renew presence\n";

    music::HalfRateMono resampler;
    const short first[] = {8192, 8192};
    const short next[] = {0, 0, 16384, 0, 16384, 16384};
    const auto frame = music::Milliseconds(music::captureFrameMs);
    std::vector<float> mono;
    std::vector<music::Clock::time_point> times;
    const auto collect = [&](float sample, music::Clock::time_point origin, double offset) {
        mono.push_back(sample);
        times.push_back(origin + music::Milliseconds(offset * music::captureFrameMs));
    };
    resampler.Consume(first, 1, now, collect);
    resampler.Consume(next, 3, now + frame, collect);
    if (mono != std::vector<float>{0.125f, 0.375f} ||
        times[0] != now + music::Milliseconds(0.5 * music::captureFrameMs) ||
        std::abs(std::chrono::duration<double, std::micro>(times[1] - times[0]).count() -
                 1000000.0 / music::analysisRate) > 0.2) return 1;
    resampler.Consume(first, 1, now, collect);
    resampler.Reset();
    resampler.Consume(nullptr, 1, now + frame, collect);
    if (mono.size() != 2) return 1;
    std::cout << "PASS half-rate mono follows sample midpoints across an odd packet and discards carry on a gap\n";

    music::Tracker beats;
    music::Snapshot beatStream;
    std::optional<music::Clock::time_point> lastBeat;
    std::vector<double> errors;
    constexpr double pi = 3.141592653589793;
    for (int step = 0; step < 3600; ++step) {
        for (int i = 0; i < 441; ++i) {
            const int phase = (step * 441 + i) % (music::captureRate / 2);
            const double t = phase / static_cast<double>(music::captureRate);
            const double click = t < .018 ? .6 * (1 - t / .018) * std::sin(2 * pi * 1100 * t) : 0;
            packet[2 * i] = packet[2 * i + 1] = static_cast<short>(160 + 32767 * click);
        }
        const auto at = now + step * 10ms;
        beats.Consume(packet.data(), 441, at, at + 12ms, beatStream);
        if (step >= 800 && beatStream.beatAt && beatStream.beatAt != lastBeat) {
            lastBeat = beatStream.beatAt;
            const double seconds = std::chrono::duration<double>(*lastBeat - now).count();
            errors.push_back(std::abs(seconds - std::round(2 * seconds) / 2) * 1000);
        }
    }
    std::sort(errors.begin(), errors.end());
    if (errors.size() < 30 || errors[errors.size() / 2] > 35) {
        std::cerr << "FAIL 120 BPM capture-clock test: " << errors.size() << " beats, median error "
                  << (errors.empty() ? -1.0 : errors[errors.size() / 2]) << " ms\n";
        return 1;
    }
    std::cout << "PASS 120 BPM with 441-frame capture packets: " << errors.size()
              << " beats, median capture-clock error " << errors[errors.size() / 2] << " ms\n";
    return 0;
}
