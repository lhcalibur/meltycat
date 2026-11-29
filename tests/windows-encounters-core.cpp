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

    cat::Pose Frame(LONG x, bool overCat = false, bool newPerch = false) {
        if (x != previousX) ++inputTick;
        previousX = x;
        animation.Observe(now, POINT{x, 80}, inputTick, 1.0f, overCat);
        const auto pose = animation.Sample(now, Gdiplus::PointF{static_cast<float>(x), 80.0f}, 1.0f, newPerch);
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
    driver.animation.AttendGuest(movedGuest, Level::LevelTwo);
    pose = driver.Hold(100, 100);
    Check(driver.animation.AttentionOnGuest() && !driver.animation.BracedAtGuest() &&
          pose.brace > 0.0f && pose.brace < 1.0f && Near(pose.cursor.X, movedGuest.X) &&
          Near(pose.cursor.Y, movedGuest.Y),
          "the cat follows the updated target and does not report a partial brace", failures);
    pose = driver.Hold(100, 50);
    Check(driver.animation.BracedAtGuest() && pose.brace == 1.0f && pose.chatter == 0.0f,
          "the full level-two brace reports success for the guest", failures);

    driver.animation.ReleaseGuest();
    pose = driver.Hold(100, 60);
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
    Check(withGuest.animation.AttentionOnGuest(), "the cat returns after 1.5 seconds still", failures);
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
    Check(pose.alert == 1.0f, "a present guest keeps the cat visibly awake without input", failures);
    idle.animation.ReleaseGuest();
    pose = idle.Hold(100, 60);
    Check(pose.alert == 0.0f && pose.tailMotion > 0.9f,
          "release restores real idle and eases into the sleep animation", failures);
}

} // namespace

int main() {
    int failures = 0;
    CheckGuestRequests(failures);
    CheckPlayerHunt(failures);
    CheckPettingAndSleep(failures);
    return failures ? 1 : 0;
}
