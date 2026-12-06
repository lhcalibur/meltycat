#include "../src/animation.h"

#include <cmath>
#include <iostream>
#include <string_view>

namespace {

using namespace std::chrono_literals;
using Level = cat::Animation::GuestHuntLevel;

const Gdiplus::PointF guest{32.0f, 55.0f};

void Check(bool condition, std::string_view label, int& failures) {
    std::cout << (condition ? "PASS " : "FAIL ") << label << '\n';
    failures += !condition;
}

bool Near(float a, float b) {
    return std::abs(a - b) < 0.05f;
}

struct Driver {
    cat::Animation animation;
    cat::Animation::Clock::time_point now = cat::Animation::Clock::time_point{} + 120s;
    LONG previousX = 100;
    DWORD inputTick = 1000;
    music::Motion groove;

    cat::Pose Frame(LONG x, bool overCat = false, bool newPerch = false, bool sleepGame = false, bool music = false) {
        if (x != previousX) ++inputTick;
        previousX = x;
        animation.Observe(now, POINT{x, 80}, inputTick, 1.0f, overCat, newPerch, sleepGame, music);
        const auto pose = animation.Sample(now, Gdiplus::PointF{static_cast<float>(x), 80.0f}, 1.0f, newPerch, groove);
        now += 10ms;
        return pose;
    }

    cat::Pose Hold(LONG x, int frames) {
        cat::Pose pose{};
        for (int i = 0; i < frames; ++i) pose = Frame(x);
        return pose;
    }
};

void CheckGuestRequests(int& failures) {
    Driver driver;
    driver.animation.AttendGuest(guest, Level::LevelOne);
    const auto first = driver.Frame(100, false, true);
    Check(Near(first.cursor.X, guest.X) && Near(first.cursor.Y, guest.Y),
          "the guest is the initial gaze target on a new perch", failures);
    auto pose = driver.Hold(100, 60);
    Check(driver.animation.AttentionOnGuest() && !driver.animation.BracedAtGuest() &&
          pose.alert == 1.0f && pose.hunt == 1.0f && pose.brace == 0.0f,
          "a level-one request wakes the cat and presents hunt without a brace", failures);

    const Gdiplus::PointF movedGuest{12.0f, 63.0f};
    driver.animation.AttendGuest(movedGuest, Level::LevelZero);
    pose = driver.Hold(100, 100);
    Check(driver.animation.AttentionOnGuest() && !driver.animation.BracedAtGuest() && pose.hunt == 0.0f &&
          pose.brace == 0.0f && Near(pose.cursor.X, movedGuest.X) && Near(pose.cursor.Y, movedGuest.Y),
          "level zero watches the updated target without hunting", failures);
    driver.animation.AttendGuest(movedGuest, Level::LevelTwo);
    pose = driver.Hold(100, 18);
    Check(!driver.animation.BracedAtGuest() && pose.brace > 0.0f && pose.brace < 1.0f,
          "the cat does not report a partial guest brace", failures);
    pose = driver.Frame(100);
    Check(driver.animation.BracedAtGuest() && pose.brace == 1.0f && pose.chatter == 0.0f,
          "the guest brace reaches full level two in 0.19 seconds", failures);

    driver.animation.ReleaseGuest();
    pose = driver.Hold(100, 90);
    Check(!driver.animation.AttentionOnGuest() && !driver.animation.BracedAtGuest() &&
          Near(pose.cursor.X, 100.0f) && Near(pose.cursor.Y, 80.0f) && pose.hunt == 0.0f && pose.brace == 0.0f,
          "release clears the guest results and returns the cat to its default target", failures);
}

void CheckPlayerHunt(int& failures) {
    Driver withGuest;
    Driver alone;
    withGuest.animation.AttendGuest(guest, Level::LevelOne);
    bool keptGuest = true;
    for (LONG x = 100; x <= 200; ++x) {
        withGuest.Frame(x);
        alone.Frame(x);
        keptGuest &= withGuest.animation.AttentionOnGuest();
    }
    Check(keptGuest, "an ordinary sweep does not take attention from the guest", failures);

    int takeover = -1;
    int levelOne = -1;
    int levelTwo = -1;
    int levelThree = -1;
    bool sameRealPresentation = true;
    for (int ms = 0; ms <= 6000; ms += 10) {
        const LONG x = (ms / 10) % 2 ? 220 : 200;
        const auto guestPose = withGuest.Frame(x);
        const auto oldPose = alone.Frame(x);
        if (takeover < 0 && !withGuest.animation.AttentionOnGuest()) takeover = ms;
        if (levelOne < 0 && oldPose.hunt > 0.0f) levelOne = ms;
        if (levelTwo < 0 && oldPose.brace > 0.0f) levelTwo = ms;
        if (levelThree < 0 && oldPose.chatter > 0.0f) levelThree = ms;
        if (takeover >= 0) {
            sameRealPresentation &= guestPose.brace == oldPose.brace && guestPose.chatter == oldPose.chatter &&
                                    !withGuest.animation.BracedAtGuest();
        }
    }
    Check(takeover == levelOne && levelOne == 160,
          "the real shake takes the cat at the v0.2.1 level-one onset", failures);
    Check(levelTwo == 2170 && levelThree == 5680 && sameRealPresentation,
          "real level two and three build on the old schedule with a guest present", failures);

    cat::Pose pose{};
    bool keptPlayer = true;
    for (int i = 1; i <= 300; ++i) {
        pose = withGuest.Frame(i % 2 ? 201 : 200);
        keptPlayer &= !withGuest.animation.AttentionOnGuest();
    }
    Check(keptPlayer && pose.hunt == 0.0f && Near(pose.cursor.X, 200.5f),
          "slow movement keeps the player's attention after the real hunt has ended", failures);
    withGuest.Hold(200, 149);
    Check(!withGuest.animation.AttentionOnGuest(), "the cat has not returned before 1.5 seconds still", failures);
    withGuest.Frame(200);
    Check(withGuest.animation.AttentionOnGuest(), "the cat returns after 1.5 seconds still if the hunt has eased out", failures);

    Driver shortShake;
    shortShake.animation.AttendGuest(guest, Level::LevelOne);
    shortShake.Hold(100, 60);
    for (int i = 1; i <= 45; ++i) shortShake.Frame(i % 2 ? 120 : 100);
    auto easing = shortShake.Hold(120, 150);
    const bool stillFollowing = !shortShake.animation.AttentionOnGuest() && easing.hunt > 0.0f;
    auto beforeHandoff = easing;
    for (int i = 0; i < 80 && !shortShake.animation.AttentionOnGuest(); ++i) {
        beforeHandoff = easing;
        easing = shortShake.Frame(120);
    }
    Check(stillFollowing && shortShake.animation.AttentionOnGuest() &&
          beforeHandoff.hunt == 0.0f && Near(beforeHandoff.cursor.X, 120.0f),
          "a waiting guest gets attention only after the player's hunt has eased out", failures);
}

void CheckPettingAndSleep(int& failures) {
    Driver driver;
    driver.animation.AttendGuest(guest, Level::LevelTwo);
    driver.Hold(100, 200);
    cat::Pose pose{};
    for (int i = 1; i <= 330; ++i) pose = driver.Frame(i % 2 ? 103 : 100, true);
    Check(pose.squint > 0.9f && !driver.animation.AttentionOnGuest() && !driver.animation.BracedAtGuest(),
          "petting takes priority and clears the guest's brace result", failures);
    driver.Hold(100, 80);
    Check(driver.animation.AttentionOnGuest(), "attention can return when petting ends", failures);

    Driver idle;
    idle.animation.AttendGuest(guest, Level::LevelOne);
    pose = idle.Hold(100, 2100);
    Check(pose.alert == 1.0f, "an attend request keeps the cat visibly awake without input", failures);
    idle.animation.ReleaseGuest();
    pose = idle.Hold(100, 60);
    Check(pose.alert == 0.0f && pose.tailMotion == 0.5f,
          "release restores the cat's real light sleep", failures);
}

void CheckCatLife(int& failures) {
    Driver cat;
    const auto awake = cat.Hold(100, 600);
    cat.Frame(100);
    const auto light = cat.Hold(100, 60);
    Check(awake.alert == 1 && cat.animation.AsleepFromInput() && !cat.animation.DeepAsleep() &&
          light.eyeOpen == 0 && light.tailMotion == 0.5f && light.dreamCount == 0 && light.earTwitch == 0,
          "life: six seconds idle enters light sleep with a half-amplitude tail and no Zs", failures);
    cat.Frame(123);
    cat.Hold(123, 30);
    Check(!cat.animation.AsleepFromInput(), "life: the existing mouse burst wakes light sleep", failures);

    Driver keyboard;
    keyboard.Hold(100, 650);
    ++keyboard.inputTick;
    keyboard.Frame(100);
    const bool oneKeyStillSleeps = keyboard.animation.AsleepFromInput();
    keyboard.Hold(100, 60);
    ++keyboard.inputTick;
    keyboard.Frame(100);
    Check(oneKeyStillSleeps && !keyboard.animation.AsleepFromInput(),
          "life: a pair of stationary input events wakes light sleep, but one does not", failures);

    cat.Hold(123, 3569);
    Check(!cat.animation.DeepAsleep(), "life: the first light phase lasts the full 30 seconds", failures);
    const auto deep = cat.Hold(123, 30);
    Check(cat.animation.DeepAsleep() && deep.eyeOpen == 0 && deep.tailMotion == 0 && deep.dreamCount > 0,
          "life: deep sleep rests the tail and draws Zs", failures);
    cat.Frame(148);
    const auto twitch = cat.Frame(148);
    Check(cat.animation.DeepAsleep() && twitch.earTwitch != 0 && !cat.animation.SleepInterrupted(),
          "life: ordinary mouse travel twitches an ear without waking deep sleep", failures);
    cat.Hold(148, 50);
    cat.Frame(173);
    const auto limited = cat.Frame(173);
    Check(cat.animation.DeepAsleep() && limited.earTwitch == 0, "life: deep input twitch is rate limited", failures);

    bool hearts = false, remainedDeep = true;
    for (int i = 0; i < 1000; ++i) {
        const auto pose = cat.Frame(i % 2 ? 173 : 176, true);
        hearts |= pose.petSymbolCount > 0 && !pose.petIsNote;
        remainedDeep &= cat.animation.DeepAsleep() && pose.eyeOpen == 0;
    }
    Check(hearts && remainedDeep, "life: petting deep sleep produces hearts without waking it", failures);
    cat.Hold(173, 100);
    cat.Frame(173, false, true);
    const auto switched = cat.Frame(173);
    Check(cat.animation.DeepAsleep() && switched.earTwitch != 0, "life: a window switch only twitches the ear", failures);

    bool interrupted = false;
    cat::Pose pose{};
    for (int i = 0; i < 50; ++i) {
        pose = cat.Frame(i % 2 ? 173 : 193);
        interrupted |= cat.animation.SleepInterrupted();
    }
    Check(interrupted && !cat.animation.AsleepFromInput() && pose.hunt > 0.8f,
          "life: the existing level-one shake interrupts deep sleep and starts a hunt", failures);

    Driver cycle;
    cycle.Hold(100, 3601);
    int frames = 0;
    while (cycle.animation.DeepAsleep() && frames <= 18000) {
        cycle.Frame(100);
        ++frames;
    }
    pose = cycle.Hold(100, 15);
    Check(frames >= 12000 && frames <= 18001 && cycle.animation.AsleepFromInput() &&
          !cycle.animation.DeepAsleep() && pose.tailMotion == 0.5f && pose.tailWave > 0 && pose.earTwitch != 0,
          "life: deep sleep surfaces to light with a tail ripple and ear flick", failures);

    Driver covered;
    covered.Hold(100, 3601);
    covered.animation.DozeForGuest(false);
    for (int i = 0; covered.animation.DeepAsleep() && i <= 18000; ++i) covered.Frame(100, false, false, true);
    covered.Frame(125, false, false, true);
    for (int i = 0; i < 40; ++i) pose = covered.Frame(125, false, false, true);
    Check(!covered.animation.AsleepFromInput() && pose.eyeOpen == 0,
          "life: a hidden light phase can wake underneath a guest's doze", failures);
    covered.animation.ReleaseGuest();
    pose = covered.Hold(125, 40);
    Check(pose.alert > 0.9f, "life: signal-end release reveals the real awake state", failures);
}

void CheckMusicLife(int& failures) {
    Driver cat;
    cat.Hold(100, 3601);
    Check(cat.animation.DeepAsleep(), "music: the cat starts this trial in natural deep sleep", failures);
    cat.Frame(100, false, false, false, true);
    Check(cat.animation.SleepInterruption() == cat::Animation::Interruption::Music && !cat.animation.AsleepFromInput(),
          "music: confirmed playback wakes deep sleep without a hunt gesture", failures);
    cat.groove = {1, -1};
    bool deepWhilePlaying = false, hunted = false, noddedWithEyesClosed = false;
    for (int i = 0; i < 5000; ++i) {
        const auto pose = cat.Frame(100, false, false, false, true);
        deepWhilePlaying |= cat.animation.DeepAsleep();
        hunted |= pose.hunt > 0;
        noddedWithEyesClosed |= cat.animation.AsleepFromInput() && pose.eyeOpen == 0 &&
                                pose.grooveNod > 0.9f && pose.grooveTilt < -0.9f;
    }
    Check(!deepWhilePlaying && !hunted && cat.animation.AsleepFromInput(),
          "music: a long song permits light sleep but prevents deep sleep and hunting", failures);
    Check(noddedWithEyesClosed, "music: light sleep keeps the full groove", failures);
    cat.Frame(100);
    cat.Hold(100, 2999);
    Check(!cat.animation.DeepAsleep(), "music: a full light phase follows logical playback end", failures);
    cat.Frame(100);
    Check(cat.animation.DeepAsleep(), "music: deep sleep returns at the end of the fresh light phase", failures);

    Driver shortSong;
    shortSong.Frame(100, false, false, false, true);
    shortSong.Hold(100, 3599);
    Check(!shortSong.animation.DeepAsleep(), "music: the normal six-second idle follows a short song ending awake", failures);
    shortSong.Frame(100);
    Check(shortSong.animation.DeepAsleep(), "music: a short song leaves both idle and first-light intervals", failures);

    Driver yielding;
    yielding.groove = {1, 1};
    const auto full = yielding.Hold(100, 40);
    yielding.animation.AttendGuest(guest, Level::LevelZero);
    const auto entering = yielding.Frame(100);
    const auto attending = yielding.Hold(100, 30);
    yielding.animation.ReleaseGuest();
    const auto leaving = yielding.Frame(100);
    const auto released = yielding.Hold(100, 30);
    Check(full.grooveNod == 1 && entering.grooveNod > 0.9f && entering.grooveNod < 1 &&
          attending.grooveNod == 0 && leaving.grooveNod > 0 && leaving.grooveNod < 0.1f && released.grooveNod == 1,
          "music: an attending guest smoothly takes and releases the groove", failures);
    cat::Pose hunting{};
    for (int i = 0; i < 70; ++i) hunting = yielding.Frame(i % 2 ? 100 : 124);
    Check(hunting.hunt > 0 && hunting.grooveNod == 0 && hunting.grooveTilt == 0,
          "music: a real hunt takes priority over nod and tilt", failures);
}

void CheckDozeAndPeek(int& failures) {
    Driver driver;
    driver.Frame(100);
    driver.Frame(124);
    driver.Hold(124, 30);
    driver.animation.DozeForGuest(false);
    auto pose = driver.Hold(124, 50);
    Check(!driver.animation.CatLooking() && !driver.animation.AttentionOnGuest() &&
          pose.alert == 0.0f && pose.pawTuckLeft == 0.0f && pose.pawTuckRight == 0.0f,
          "doze closes the cat's eyes with both paws out", failures);
    for (int i = 1; i <= 120; ++i) pose = driver.Frame(i % 2 ? 125 : 124);
    Check(!driver.animation.CatLooking() && pose.alert == 0.0f && pose.hunt == 0.0f,
          "ordinary cursor activity does not override a doze", failures);

    const auto sleeping = pose;
    driver.animation.DozeForGuest(true);
    pose = driver.Hold(124, 24);
    Check(driver.animation.CatLooking() && pose.eyeOpen > 0.0f && pose.eyeOpen < 0.6f,
          "peek opens the eyes gradually while catLooking follows", failures);
    pose = driver.Hold(124, 100);
    Check(Near(pose.eyeOpen, 0.6f) && pose.alert == sleeping.alert && pose.swing == sleeping.swing &&
          pose.tailMotion == sleeping.tailMotion && pose.tailWave == sleeping.tailWave &&
          pose.cursor.X == sleeping.cursor.X && pose.cursor.Y == sleeping.cursor.Y &&
          pose.earTwitch == 0.0f && pose.dreamCount == 0,
          "an early peek freezes the sleeping pose including the still-active tail", failures);
    driver.animation.DozeForGuest(false);
    pose = driver.Hold(124, 30);
    Check(driver.animation.CatLooking() && pose.eyeOpen > 0 && pose.eyeOpen < 0.6f && pose.swing == sleeping.swing,
          "the body remains still while the peek closes", failures);
    pose = driver.Hold(124, 50);
    Check(!driver.animation.CatLooking() && pose.alert == 0.0f && pose.eyeOpen == 0.0f,
          "the peek closes back into a doze", failures);

    driver.animation.ReleaseGuest();
    pose = driver.Hold(124, 30);
    Check(driver.animation.CatLooking() && pose.alert == 1.0f,
          "release restores real activity that accumulated under doze", failures);

    Driver idle;
    idle.Frame(100);
    idle.Frame(124);
    idle.Hold(124, 30);
    idle.animation.DozeForGuest(false);
    pose = idle.Hold(124, 1300);
    Check(pose.tailMotion == 0.0f && pose.pawTuckLeft == 0.0f && pose.pawTuckRight == 0.0f,
          "real idle does not restart the doze's visible nap", failures);
    for (int i = 1; i <= 45; ++i) pose = idle.Frame(i % 2 ? 144 : 124);
    Check(idle.animation.CatLooking() && pose.alert > 0.5f && pose.hunt > 0.0f,
          "the existing shake overrides the sleeping presentation", failures);
    pose = idle.Hold(144, 230);
    Check(!idle.animation.CatLooking() && pose.alert == 0.0f,
          "after the shake and cursor hold, the guest's doze applies again", failures);
}

void CheckReturnToDoze(int& failures) {
    Driver levelOne;
    levelOne.animation.DozeForGuest(false);
    levelOne.Hold(100, 60);
    for (int i = 1; i <= 45; ++i) levelOne.Frame(i % 2 ? 120 : 100);
    const auto following = levelOne.Hold(120, 149);
    auto easing = levelOne.Frame(120);
    bool stayedAwake = following.alert == 1.0f && easing.hunt > 0.0f && easing.hunt < following.hunt;
    for (int i = 0; i < 80 && easing.hunt > 0.0f; ++i) {
        stayedAwake &= easing.alert == 1.0f;
        easing = levelOne.Frame(120);
    }
    const auto closing = levelOne.Frame(120);
    const auto asleep = levelOne.Hold(120, 60);
    Check(stayedAwake && easing.hunt == 0.0f && easing.alert == 1.0f &&
          closing.alert > 0.0f && closing.alert < easing.alert &&
          asleep.alert == 0.0f && asleep.hunt == 0.0f,
          "level one eases out while following the cursor before closing the eyes", failures);

    for (const int shakeFrames : {380, 610}) {
        Driver bracing;
        bracing.animation.DozeForGuest(false);
        bracing.Hold(100, 60);
        cat::Pose hunting{};
        for (int i = 1; i <= shakeFrames; ++i) hunting = bracing.Frame(i % 2 ? 120 : 100);
        const bool levelThree = shakeFrames == 610;
        const bool reachedLevel = hunting.brace > 0.9f && (hunting.chatter > 0.9f) == levelThree;
        auto previous = bracing.Hold(100, 199);
        bool staysSmooth = previous.brace == 1.0f && previous.alert == 1.0f;
        int loweringFrames = 0;
        int closingFrames = 0;
        for (int i = 0; i < 140; ++i) {
            const auto pose = bracing.Frame(100);
            staysSmooth &= pose.brace <= previous.brace && previous.brace - pose.brace < 0.04f &&
                           pose.alert <= previous.alert && previous.alert - pose.alert < 0.03f;
            if (pose.brace > 0.0f && pose.brace < 1.0f) {
                staysSmooth &= pose.alert == 1.0f;
                ++loweringFrames;
            }
            if (pose.alert > 0.0f && pose.alert < 1.0f) ++closingFrames;
            previous = pose;
        }
        Check(reachedLevel && staysSmooth && loweringFrames >= 65 && closingFrames >= 40 &&
              previous.brace == 0.0f && previous.alert == 0.0f && previous.hunt == 0.0f,
              levelThree ? "level three settles the brace before closing the eyes"
                         : "level two settles the brace before closing the eyes", failures);
    }

    Driver withPeek;
    withPeek.animation.DozeForGuest(false);
    withPeek.Hold(100, 60);
    for (int i = 1; i <= 45; ++i) withPeek.Frame(i % 2 ? 120 : 100);
    withPeek.animation.DozeForGuest(true);
    withPeek.Hold(120, 149);
    const auto yielding = withPeek.Hold(120, 20);
    const auto settling = withPeek.Hold(120, 32);
    const auto peeking = withPeek.Hold(120, 100);
    Check(yielding.alert == 1.0f && yielding.hunt > 0.0f &&
          settling.alert > 0.0f && settling.alert < 0.8f && settling.hunt == 0.0f &&
          peeking.alert == 0.0f && peeking.hunt == 0.0f && Near(peeking.eyeOpen, 0.6f),
          "a pending peek lets the cat settle before showing its half-open eyes", failures);
}

} // namespace

int main() {
    int failures = 0;
    CheckGuestRequests(failures);
    CheckPlayerHunt(failures);
    CheckPettingAndSleep(failures);
    CheckCatLife(failures);
    CheckMusicLife(failures);
    CheckDozeAndPeek(failures);
    CheckReturnToDoze(failures);
    return failures ? 1 : 0;
}
