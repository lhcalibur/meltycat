#include "../src/music.cpp"

#include <iostream>
#include <vector>

int main() {
    if (!music::IsPlayerImageName(L"sPoTiFy.ExE") ||
        !music::IsPlayerImageName(L"CLOUDMUSIC.EXE") || !music::IsPlayerImageName(L"kugou.ExE") ||
        !music::IsPlayerImageName(L"qqmusic.EXE") || !music::IsPlayerImageName(L"sodamusic.EXE") ||
        !music::IsPlayerImageName(L"kWmUsIc.ExE") || !music::IsPlayerImageName(L"aPpLeMuSiC.ExE") ||
        music::IsPlayerImageName(L"Spotify.exe.bak") || music::IsPlayerImageName(L"cloudmusic2.exe") ||
        music::IsPlayerImageName(L"chrome.exe") || music::IsPlayerImageName(L"msedge.exe") ||
        music::IsPlayerImageName(L"Teams.exe")) return 1;
    std::cout << "PASS music player executable names use exact case-insensitive matching\n";

    using namespace std::chrono_literals;
    const auto now = music::Clock::time_point{} + 30s;
    const music::Snapshot quiet;
    const music::Snapshot failed{now, {}, music::CaptureStatus::Unavailable};
    music::Snapshot sounded{now, now - 100ms, music::CaptureStatus::Ready, 120, .55};
    music::MusicMood mood;
    using Mode = music::GrooveMode;
    if (music::SupportsBuild(19045) || !music::SupportsBuild(20348) || !music::SupportsBuild(22000) ||
        quiet.Present(now) || failed.Present(now) || !sounded.Present(now + 4999ms) ||
        sounded.Present(now + 5s) || mood.Update(now, failed) != Mode::Off) return 1;
    std::cout << "PASS music build gate, failure and silence, and separate audio and head-motion holds\n";

    if (mood.Update(now, sounded) != Mode::Nod) return 1;
    sounded.certainty = .45;
    if (mood.Update(now + 100ms, sounded) != Mode::Nod) return 1;
    sounded.certainty = .35;
    if (mood.Update(now + 200ms, sounded) != Mode::Sway) return 1;
    sounded.certainty = .45;
    if (mood.Update(now + 300ms, sounded) != Mode::Sway ||
        mood.Update(now + 601ms, sounded) != Mode::Off) return 1;
    std::cout << "PASS Mac mood enters immediately at high certainty and exits with hysteresis\n";

    music::MusicMood heldMood;
    for (int i = 0; i <= 16; ++i) {
        const auto at = now + i * 250ms;
        const music::Snapshot held{at, at, music::CaptureStatus::Ready, i % 2 ? 80.0 : 160.0, .32};
        if (heldMood.Update(at, held) != (i < 16 ? Mode::Sway : Mode::Nod)) return 1;
    }
    const music::Snapshot slow{now + 5s, now + 4s, music::CaptureStatus::Ready, 80, .45};
    if (heldMood.Update(now + 5s, slow) != Mode::Nod ||
        heldMood.Update(now + 6s + 1ms, {now + 6s + 1ms, slow.beatAt, slow.status, 80, .55}) != Mode::Sway) return 1;
    std::cout << "PASS Mac mood uses four seconds for low certainty and accepts half tempo and slow beat gaps\n";

    music::Groove groove;
    groove.Add({now + 2500ms, now + 500ms, now + 1s, now + 1500ms, now + 2s});
    music::Motion firstPeak, nextPeak, between, faded;
    for (int i = 0; i <= 335; ++i) {
        const auto motion = groove.Update(now + i * 10ms, i < 260 ? music::GrooveMode::Nod : music::GrooveMode::Off);
        if (i == 205) firstPeak = motion;
        if (i == 235) between = motion;
        if (i == 255) nextPeak = motion;
        faded = motion;
    }
    if (std::abs(firstPeak.nod - 1) > 1e-9 || std::abs(nextPeak.nod - 1) > 1e-9 ||
        firstPeak.tilt < 0.5 || nextPeak.tilt > -0.5 || between.nod != 0 ||
        faded.nod != 0 || faded.tilt != 0 || groove.Amount() != 0) return 1;
    std::cout << "PASS Mac groove peaks once per beat, alternates lean, and fades to rest\n";

    constexpr auto speakerLatency = 23ms;
    music::Tracker tracker(speakerLatency);
    music::Snapshot stream{{}, {}, music::CaptureStatus::PlayerInaudible};
    std::array<short, 882> packet{};
    for (int i = 0; i < 30; ++i)
        tracker.Consume(packet.data(), 441, now + i * 10ms, stream);
    if (stream.heardAt || stream.beatAt || stream.status != music::CaptureStatus::PlayerInaudible) return 1;
    packet.fill(40);
    tracker.Consume(packet.data(), 441, now + 300ms, stream);
    const auto heard = now + 300ms + speakerLatency;
    if (stream.heardAt != heard || !stream.Present(heard)) return 1;
    for (int i = 31; i < 550; ++i)
        tracker.Consume(nullptr, 441, now + i * 10ms, stream);
    if (stream.heardAt != heard || stream.Present(heard + 5s)) return 1;
    std::cout << "PASS mono RMS threshold, output latency on sound, and silence never renews presence\n";

    music::HalfRateMono resampler;
    const short first[] = {8192, 8192};
    const short next[] = {0, 0, 16384, 8192, 16384, 16384};
    const auto frame = music::Milliseconds(music::captureFrameMs);
    std::vector<float> mono;
    std::vector<music::Clock::time_point> times;
    resampler.Consume(first, 1, [&](float sample, UINT32 offset) {
        mono.push_back(sample);
        times.push_back(now + music::Milliseconds(offset * music::captureFrameMs));
    });
    resampler.Consume(next, 3, [&](float sample, UINT32 offset) {
        mono.push_back(sample);
        times.push_back(now + frame + music::Milliseconds(offset * music::captureFrameMs));
    });
    if (mono != std::vector<float>{0.25f, 0.375f} || times[0] != now ||
        std::abs(std::chrono::duration<double, std::micro>(times[1] - times[0]).count() -
                 1000000.0 / music::analysisRate) > 0.2) return 1;
    resampler.Consume(first, 1, [](float, UINT32) {});
    resampler.Reset();
    resampler.Consume(nullptr, 1, [&](float sample, UINT32) { mono.push_back(sample); });
    if (mono.size() != 3 || mono.back() != 0) return 1;
    std::cout << "PASS half-rate mono uses the Mac's integer sample phase across odd packets and resets on a gap\n";

    constexpr double pi = 3.141592653589793;
    for (int bpm : {80, 120, 150}) {
        music::Tracker beats(speakerLatency);
        music::MusicMood trackMood;
        music::Snapshot beatStream;
        std::optional<music::Clock::time_point> lastBeat;
        std::optional<music::Clock::time_point> firstNod;
        int steadyNods = 0;
        std::vector<double> errors;
        const double period = 60.0 / bpm;
        for (int step = 0; step < 3600; ++step) {
            for (int i = 0; i < 441; ++i) {
                const int phase = (step * 441 + i) % (music::captureRate * 60 / bpm);
                const double t = phase / static_cast<double>(music::captureRate);
                const double click = t < .018 ? .6 * (1 - t / .018) * std::sin(2 * pi * 1100 * t) : 0;
                packet[2 * i] = packet[2 * i + 1] = static_cast<short>(160 + 32767 * click);
            }
            const auto at = now + step * 10ms;
            beats.Consume(packet.data(), 441, at, beatStream);
            if (trackMood.Update(at + 12ms, beatStream) == Mode::Nod) {
                if (!firstNod) firstNod = at;
                if (step >= 1200) ++steadyNods;
            }
            if (step >= 800 && beatStream.beatAt && beatStream.beatAt != lastBeat) {
                lastBeat = beatStream.beatAt;
                const double seconds = std::chrono::duration<double>(*lastBeat - now - speakerLatency).count();
                errors.push_back(std::abs(seconds - std::round(seconds / period) * period) * 1000);
            }
        }
        const auto allBeats = beats.TakeBeats();
        std::sort(errors.begin(), errors.end());
        const double median = errors.empty() ? -1 : errors[errors.size() / 2];
        const double firstNodSeconds = firstNod ? std::chrono::duration<double>(*firstNod - now).count() : -1;
        const auto startupLimit = bpm == 80 ? 10s : 8s;
        if (allBeats.size() <= errors.size() || !std::is_sorted(allBeats.begin(), allBeats.end()) ||
            !beats.TakeBeats().empty() || errors.size() < 30 || median > (bpm == 120 ? 10 : 35) ||
            !firstNod || *firstNod - now >= startupLimit || steadyNods < 2300) {
            std::cerr << "FAIL " << bpm << " BPM: " << allBeats.size() << " timestamps, "
                      << steadyNods << " nod frames after 12 seconds, first nod at " << firstNodSeconds
                      << " s, median capture-clock error " << median << " ms\n";
            return 1;
        }
        std::cout << "PASS " << bpm << " BPM with 441-frame packets: first nod at "
                  << firstNodSeconds << " s, " << errors.size()
                  << " beats, median error against compensated click time " << median << " ms\n";
        const auto lastSound = beatStream.heardAt;
        for (int gap = 0; gap < 50; ++gap)
            beats.Consume(nullptr, 441, now + 36s + gap * 10ms, beatStream);
        if (beatStream.tempo <= 0 || !beatStream.beatAt || beatStream.heardAt != lastSound) {
            std::cerr << "FAIL a 500 ms quiet section discarded beat tracking or renewed audible presence\n";
            return 1;
        }
    }
    return 0;
}
