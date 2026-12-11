#include "animation.h"

#include <algorithm>
#include <cmath>

namespace cat {
namespace {

using namespace std::chrono_literals;

constexpr auto idleDuration = 6s;
constexpr auto firstLightDuration = 30s;
constexpr auto inputTwitchInterval = 3s;
constexpr float stirDuration = 0.5f;
constexpr auto inputPairWindow = 700ms;
constexpr auto returnStill = 1500ms;
constexpr float guestBraceTime = 0.19f;
constexpr float mouseWakeDistance = 20.0f;
constexpr float huntSpeed = 1450.0f;
constexpr float huntMotionTime = 0.115f;
constexpr float sustainHuntSpeed = 700.0f;
constexpr float sustainHuntMotionTime = 0.085f;
constexpr auto huntHold = 1250ms;
constexpr auto huntMotionGap = 240ms;
constexpr float levelTwoDelay = 2.0f;
constexpr float levelThreeDelay = 3.5f;
constexpr auto levelTwoHold = 2s;
constexpr auto levelTwoResumeGrace = 120ms;
constexpr float huntRelease = 0.55f;
constexpr float braceReleaseSpeed = 0.7f;
constexpr float chatterLetterPause = 0.13f;
constexpr float chatterWordPause = 0.62f;
constexpr float pi = 3.14159265f;
constexpr float tailFadeStarts = 5.0f;
constexpr float tailStops = 12.5f;
constexpr float earTwitchDuration = 0.15f;
constexpr float earTwitchSpacing = 0.22f;
constexpr float maxPetSpeed = 460.0f;
constexpr float petStep = 2.5f;
constexpr float minPetTravel = 8.0f;
constexpr auto petOnset = 3s;
constexpr auto petMotionGap = 400ms;
constexpr auto petSlipGrace = 350ms;
constexpr float petSquintClose = 0.28f;
constexpr float petSquintOpen = 1.0f;
constexpr float pawTuckDuration = 0.7f;
constexpr float pawUntuckDuration = 0.25f;
constexpr float waveCycleDuration = 1.1f;
constexpr float waveFadeDuration = 1.4f;

constexpr std::string_view chatterWords[]{"food", "chicken", "salmon", "fish"};
constexpr std::string_view morseLetters[]{
    ".-", "-...", "-.-.", "-..", ".", "..-.", "--.", "....", "..", ".---", "-.-", ".-..", "--",
    "-.", "---", ".--.", "--.-", ".-.", "...", "-", "..-", "...-", ".--", "-..-", "-.--", "--..",
};

float Approach(float value, float target, float step) {
    return value + std::clamp(target - value, -step, step);
}

} // namespace

void Animation::AttendGuest(Gdiplus::PointF target, GuestHuntLevel level) {
    guestRequest_ = GuestRequest{GuestMode::Attend, target, level};
}

void Animation::DozeForGuest(bool peek, std::optional<Gdiplus::PointF> target) {
    guestRequest_ = GuestRequest{peek ? GuestMode::Peek : GuestMode::Doze, target.value_or(Gdiplus::PointF{}),
                                 GuestHuntLevel::LevelZero, peek && target.has_value()};
}

void Animation::ReleaseGuest() {
    guestRequest_.reset();
    followingPlayer_ = false;
}

void Animation::BeginSleep(Clock::time_point now) {
    sleepStarted_ = now;
    nextDream_ = tailStops + dreamInterval_(random_);
    dreamCount_ = 0;
    nextEarTwitch_ = nextDream_ + earTwitchInterval_(random_);
    earTwitchCount_ = 0;
    // Forty percent keep both paws out. The remaining naps split evenly between the three tucks.
    const int roll = pawTuckRoll_(random_);
    pawTuckAt_ = pawTuckDelay_(random_);
    tuckLeft_ = (roll >= 4 && roll < 6) || roll >= 8;
    tuckRight_ = roll >= 6;
}

void Animation::ObserveHunt(Clock::time_point now, float elapsed, Gdiplus::PointF delta, float distance) {
    const auto gap = now - lastHuntMotion_;
    if (gap > huntMotionGap) {
        stageMotionTime_ = 0;
        if (huntStage_ == HuntStage::LevelThree) huntStage_ = HuntStage::LevelTwo;
    }
    if (huntStage_ == HuntStage::LevelTwo && gap >= levelTwoHold &&
        now - lastLevelTwoFastSample_ > levelTwoResumeGrace) {
        huntStage_ = HuntStage::Ordinary;
        fastMotionTime_ = 0;
        fastTravel_ = 0;
        fastDisplacement_ = {};
    }
    if (huntStage_ == HuntStage::LevelOne && gap >= huntHold) huntStage_ = HuntStage::Ordinary;

    const float recent = std::exp(-elapsed / 0.22f);
    fastMotionTime_ *= recent;
    fastTravel_ *= recent;
    fastDisplacement_.X *= recent;
    fastDisplacement_.Y *= recent;

    // Once the cat is hunting, ordinary changes of pace within a shake can sustain it.
    const bool hunting = huntStage_ != HuntStage::Ordinary;
    const float speed = hunting ? sustainHuntSpeed : huntSpeed;
    if (elapsed <= 0 || elapsed > 0.08f || distance < speed * elapsed) return;

    // Give a shake that started just before the hold expired time to reverse direction.
    if (huntStage_ == HuntStage::LevelTwo && gap < levelTwoHold) lastLevelTwoFastSample_ = now;

    // A quick sweep in one direction has nearly the same travel and displacement.
    const float weight = std::min(1.0f, 4200.0f * elapsed / distance);
    fastTravel_ += distance * weight;
    fastDisplacement_.X += delta.X * weight;
    fastDisplacement_.Y += delta.Y * weight;
    fastMotionTime_ += std::min(elapsed, 0.036f);
    const float motionTime = hunting ? sustainHuntMotionTime : huntMotionTime;
    const float displacementRatio = hunting ? 0.86f : 0.72f;
    if (fastMotionTime_ >= motionTime &&
        std::hypot(fastDisplacement_.X, fastDisplacement_.Y) < displacementRatio * fastTravel_) {
        if (huntStage_ == HuntStage::Ordinary) {
            huntStage_ = HuntStage::LevelOne;
        } else if (huntStage_ != HuntStage::LevelThree) {
            // Tolerate brief reversals, but only count samples that meet the hunt conditions.
            stageMotionTime_ += elapsed;
            const bool levelOne = huntStage_ == HuntStage::LevelOne;
            if (stageMotionTime_ >= (levelOne ? levelTwoDelay : levelThreeDelay)) {
                huntStage_ = levelOne ? HuntStage::LevelTwo : HuntStage::LevelThree;
                stageMotionTime_ = 0;
            }
        }
        lastHuntMotion_ = now;
    }
}

void Animation::ObservePetting(Clock::time_point now, POINT cursor, float scale, float elapsed, float distance,
                               bool overCat) {
    const bool eligible = overCat && elapsed > 0 && elapsed <= 0.15f && distance <= maxPetSpeed * elapsed;
    if (eligible) lastPetEligible_ = now;
    // A stroke in progress forgives a brief slip off the head or a short pause.
    const bool slipped = !eligible && (!petStarted_ || now - lastPetEligible_ > petSlipGrace);
    const auto motionGap = petStarted_ ? petMotionGap + petSlipGrace : petMotionGap;
    if (slipped || (petStarted_ && now - lastPetMotion_ > motionGap)) {
        petStarted_.reset();
        petting_ = false;
    }
    if (!eligible || distance == 0) return;

    if (!petStarted_) {
        petStarted_ = lastPetMotion_ = now;
        petAnchor_ = cursor;
        petTravel_ = 0;
        return;
    }
    // Measure from the last accepted position so single-pixel tremors cannot sustain a stroke.
    const float step = std::hypot((cursor.x - petAnchor_.x) / scale, (cursor.y - petAnchor_.y) / scale);
    if (step < petStep) return;
    lastPetMotion_ = now;
    petAnchor_ = cursor;
    if (!petting_) {
        petTravel_ += step;
        if (petTravel_ < minPetTravel || now - *petStarted_ < petOnset) return;
        petting_ = true;
        nextPetIsNote_ = false;
        nextPetSymbol_ = now + std::chrono::milliseconds(firstPetSymbolDelayMs_(random_));
        return;
    }
    if (now < nextPetSymbol_) return;
    petSymbolsStarted_ = now;
    petIsNote_ = nextPetIsNote_ && !DeepAsleep();
    petSymbolCount_ = petIsNote_ ? 1 : petHeartSize_(random_);
    nextPetIsNote_ = pickPetNote_(random_);
    const auto interval = std::chrono::milliseconds(petSymbolIntervalMs_(random_));
    nextPetSymbol_ = now + interval + (longPetPause_(random_) ? 4s : 0s);
}

void Animation::ObserveLife(Clock::time_point now, bool activity, bool wakingInput, bool windowChanged,
                            bool huntStarted, bool music) {
    const bool musicStarted = music && !music_;
    const bool musicEnded = music_ && !music;
    if (musicEnded && life_ == LifeState::Light) phaseEnds_ = now + firstLightDuration;
    music_ = music;
    interruption_ = Interruption::None;
    if (huntStarted || musicStarted) {
        if (AsleepFromInput() || sleepGame_)
            interruption_ = huntStarted ? Interruption::Hunt : Interruption::Music;
        life_ = LifeState::Awake;
        lastActivity_ = now;
        stirredAt_.reset();
        return;
    }

    if (life_ == LifeState::Awake) {
        if (!lastActivity_) lastActivity_ = now;
        if (now - *lastActivity_ >= idleDuration) {
            life_ = LifeState::Light;
            phaseEnds_ = (musicEnded ? now : *lastActivity_ + idleDuration) + firstLightDuration;
        } else if (activity) {
            lastActivity_ = now;
        }
    }
    // A stalled frame can cross more than one boundary. Draw each duration once.
    while (!music_ && life_ != LifeState::Awake && now >= phaseEnds_) {
        const auto boundary = phaseEnds_;
        if (life_ == LifeState::Light) {
            life_ = LifeState::Deep;
            phaseEnds_ += std::chrono::seconds(deepSeconds_(random_));
            inputTwitchAt_.reset();
            stirredAt_.reset();
        } else {
            life_ = LifeState::Light;
            phaseEnds_ += std::chrono::seconds(lightSeconds_(random_));
            stirredAt_ = boundary;
        }
    }
    if (life_ == LifeState::Light && wakingInput) {
        life_ = LifeState::Awake;
        lastActivity_ = now;
        stirredAt_.reset();
    } else if (life_ == LifeState::Deep && (wakingInput || windowChanged) && !petting_ &&
               (!inputTwitchAt_ || now - *inputTwitchAt_ >= inputTwitchInterval)) {
        inputTwitchAt_ = now;
        inputTwitchSide_ = twitchRightEar_(random_) ? 1.0f : -1.0f;
    }
}

void Animation::Observe(Clock::time_point now, POINT cursor, std::optional<DWORD> inputTick, float scale,
                        bool overCat, bool windowChanged, bool sleepGame, bool music) {
    sleepGame_ = sleepGame;
    if (lastObservation_) {
        const float elapsed = std::chrono::duration<float>(now - *lastObservation_).count();
        const Gdiplus::PointF delta{(cursor.x - previousCursor_.x) / scale, (cursor.y - previousCursor_.y) / scale};
        const float distance = std::hypot(delta.X, delta.Y);
        if (distance > 0) lastCursorMotion_ = now;
        mouseTravel_ = mouseTravel_ * std::exp(-elapsed / 0.38f) + distance;
        ObservePetting(now, cursor, scale, elapsed, distance, overCat && !sleepGame_);
        const auto previousHunt = huntStage_;
        if (petting_) {
            huntStage_ = HuntStage::Ordinary;
            fastMotionTime_ = 0;
            fastTravel_ = 0;
            fastDisplacement_ = {};
            stageMotionTime_ = 0;
        } else {
            ObserveHunt(now, elapsed, delta, distance);
        }

        // Session input includes mouse, buttons, wheel and keyboard without exposing keys.
        const bool newInput = inputTick && previousInputTick_ && *inputTick != *previousInputTick_;
        const bool stationaryInput = newInput && distance == 0;
        const bool inputBurst = stationaryInput && stationaryInputAt_ &&
                                now - *stationaryInputAt_ <= inputPairWindow;
        if (stationaryInput) stationaryInputAt_ = now;

        const bool mouseBurst = distance > 0 && mouseTravel_ >= mouseWakeDistance;
        ObserveLife(now, petting_ || newInput || distance > 0, petting_ || mouseBurst || inputBurst, windowChanged,
                    previousHunt == HuntStage::Ordinary && huntStage_ != HuntStage::Ordinary, music);
    } else {
        lastActivity_ = now;
        music_ = music;
        BeginSleep(now);
    }
    previousCursor_ = cursor;
    if (inputTick) previousInputTick_ = inputTick;
    lastObservation_ = now;
}

std::string_view Animation::AdvanceChatter(float dt) {
    const auto word = chatterWords[chatterWord_];
    const auto code = morseLetters[word[chatterLetter_] - 'a'];
    const bool lastLetter = chatterLetter_ + 1 == word.size();
    const float visibleTime = chatterMarkLifetime + chatterMarkStagger * static_cast<float>(code.size() - 1);
    const float letterTime = visibleTime + (lastLetter ? chatterWordPause : chatterLetterPause);
    chatterAge_ += dt;
    if (chatterAge_ < visibleTime) return code;
    if (chatterAge_ < letterTime) return {};

    chatterAge_ -= letterTime;
    if (lastLetter) {
        chatterLetter_ = 0;
        if (chatterWord_ == 0 && ++foodRepeats_ == 3) {
            chatterWord_ = chatterAlternate_(random_);
            foodRepeats_ = 0;
        } else {
            chatterWord_ = 0;
        }
    } else {
        ++chatterLetter_;
    }
    return morseLetters[chatterWords[chatterWord_][chatterLetter_] - 'a'];
}

Pose Animation::Sample(Clock::time_point now, Gdiplus::PointF cursor, float tailDirection, bool newPerch,
                       music::Motion groove) {
    const auto elapsed = lastFrame_ ? now - *lastFrame_ : Clock::duration::zero();
    const float dt = std::min(std::chrono::duration<float>(elapsed).count(), 0.08f);
    lastFrame_ = now;

    const bool playerHunting = huntStage_ != HuntStage::Ordinary;
    if (guestRequest_ && playerHunting) {
        followingPlayer_ = true;
    } else if (followingPlayer_ && !petting_ && hunt_ == 0.0f &&
               (!lastCursorMotion_ || now - *lastCursorMotion_ >= returnStill)) {
        followingPlayer_ = false;
    }
    const bool guestHasCat = guestRequest_ && (!petting_ || sleepGame_) && !playerHunting && !followingPlayer_;
    attentionOnGuest_ = guestHasCat && guestRequest_->mode == GuestMode::Attend;
    const bool dozing = guestHasCat && guestRequest_->mode != GuestMode::Attend;
    // A peek freezes the sleeping pose after the player's pose has settled.
    const bool restingDoze = dozing && alert_ == 0.0f && hunt_ == 0.0f && brace_ == 0.0f && chatter_ == 0.0f;
    const bool peeking = restingDoze && guestRequest_->mode == GuestMode::Peek;
    const bool stillDuringPeek = restingDoze && (peeking || peek_ > 0);
    const float poseDt = stillDuringPeek ? 0.0f : dt;
    const bool guestBracing = attentionOnGuest_ && guestRequest_->level == GuestHuntLevel::LevelTwo;
    const auto target = attentionOnGuest_ ? guestRequest_->target : cursor;

    const bool realAwake = !AsleepFromInput();
    const bool awake = !dozing && (realAwake || guestRequest_.has_value());
    const bool naturalDeep = !awake && !dozing && DeepAsleep();
    // Guest doze and the visible deep nap have their own drawing clocks.
    if (naturalDeep && !presentedNaturalDeep_) {
        BeginSleep(now);
        nextDream_ = 0;
        nextEarTwitch_ = earTwitchInterval_(random_);
    } else if (dozing && !presentedDozing_) {
        BeginSleep(now);
    }
    presentedNaturalDeep_ = naturalDeep;
    presentedDozing_ = dozing;
    if (stillDuringPeek) sleepStarted_ += std::min(elapsed, now - sleepStarted_);
    const bool hunting = attentionOnGuest_ ? guestRequest_->level != GuestHuntLevel::LevelZero : awake && playerHunting;
    const bool chattering = awake && huntStage_ == HuntStage::LevelThree;
    const bool bracing = guestBracing || chattering || (awake && huntStage_ == HuntStage::LevelTwo);

    if (newPerch) {
        gaze_ = target;
        squint_ = 0;
        petSymbolCount_ = 0;
        if (!awake) alert_ = 0;
        if (!hunting) hunt_ = 0;
        if (!bracing) brace_ = 0;
        if (!chattering) chatter_ = 0;
    }
    const float follow = 1.0f - std::exp(-19.0f * poseDt);
    gaze_.X += (target.X - gaze_.X) * follow;
    gaze_.Y += (target.Y - gaze_.Y) * follow;

    // Put the braced body down before letting the head and eyes settle into the nap.
    if (!dozing || brace_ == 0.0f) {
        alert_ = Approach(alert_, awake ? 1.0f : 0.0f, poseDt / (awake ? 0.24f : 0.48f));
    }
    const float previousHunt = hunt_;
    const float release = brace_ > 0 ? huntRelease / braceReleaseSpeed : huntRelease;
    hunt_ = awake || dozing
        ? Approach(hunt_, hunting ? 1.0f : 0.0f, poseDt / (hunting ? 0.18f : release))
        : 0.0f;
    const float hunt = hunt_ * hunt_ * (3.0f - 2.0f * hunt_);
    if (bracing) {
        brace_ = Approach(brace_, 1.0f, poseDt / (guestBracing ? guestBraceTime : 1.25f));
        if (guestBracing && brace_ > 0.999999f) brace_ = 1.0f;
    } else if (!hunting && previousHunt > 0) {
        // A partly raised body relaxes over the same interval as the pupils.
        brace_ *= hunt_ / previousHunt;
    } else {
        brace_ = Approach(brace_, 0.0f, poseDt / release);
    }
    peek_ = Approach(peek_, peeking ? 1.0f : 0.0f, dt / (peeking ? 0.25f : 0.7f));
    catLooking_ = alert_ > 0.05f || peek_ > 0.05f;
    bracedAtGuest_ = guestBracing && brace_ == 1.0f;
    const float brace = brace_ * brace_ * (3.0f - 2.0f * brace_);
    tailTipPhase_ = brace > 0 ? std::fmod(tailTipPhase_ + poseDt * (5.0f + 15.0f * brace), 2.0f * pi) : 0.0f;
    const float tailTwitch = 0.36f * brace * (0.45f + 0.55f * brace) * std::sin(tailTipPhase_);

    chatter_ = Approach(chatter_, chattering ? 1.0f : 0.0f, poseDt / (chattering ? 0.16f : 0.23f));
    std::string_view chatterCode;
    if (chattering) {
        chatterCode = AdvanceChatter(dt);
    } else {
        chatterAge_ = 0;
        chatterWord_ = 0;
        chatterLetter_ = 0;
        foodRepeats_ = 0;
    }

    float dreamAge = 0;
    int visibleDreams = 0;
    float earTwitch = 0;
    bool tuckPaws = false;
    if (awake) {
        tailMotion_ = Approach(tailMotion_, 1.0f, dt / 0.35f);
    } else if (!stillDuringPeek && (dozing || naturalDeep)) {
        const float sleepAge = std::chrono::duration<float>(now - sleepStarted_).count();
        const float settle = std::clamp((sleepAge - tailFadeStarts) / (tailStops - tailFadeStarts), 0.0f, 1.0f);
        tailMotion_ = naturalDeep ? 0.0f : 1.0f - settle * settle * (3.0f - 2.0f * settle);
        tuckPaws = sleepAge >= pawTuckAt_;
        if (sleepAge >= nextDream_) {
            dreamStarted_ = nextDream_;
            dreamCount_ = dreamSize_(random_);
            nextDream_ = sleepAge + dreamInterval_(random_);
        }
        dreamAge = sleepAge - dreamStarted_;
        if (dreamCount_ > 0 && dreamAge < dreamLifetime + (dreamCount_ - 1) * dreamStagger) {
            visibleDreams = dreamCount_;
        }
        if (sleepAge >= nextEarTwitch_) {
            earTwitchStarted_ = nextEarTwitch_;
            nextEarTwitch_ = sleepAge + earTwitchInterval_(random_);
            earTwitchCount_ = earTwitchSize_(random_);
            earTwitchSide_ = twitchRightEar_(random_) ? 1.0f : -1.0f;
        }
        const float twitchAge = sleepAge - earTwitchStarted_;
        if (earTwitchCount_ > 0 && twitchAge < earTwitchCount_ * earTwitchSpacing) {
            const float phase = std::fmod(twitchAge, earTwitchSpacing) / earTwitchDuration;
            if (phase < 1.0f) earTwitch = earTwitchSide_ * std::sin(pi * phase);
        }
        if (naturalDeep && inputTwitchAt_) {
            const float phase = std::chrono::duration<float>(now - *inputTwitchAt_).count() / earTwitchDuration;
            if (phase < 1.0f) earTwitch = inputTwitchSide_ * std::sin(pi * phase);
        }
    } else if (!dozing) {
        tailMotion_ = 0.5f;
    }

    const float tuckStep = poseDt / (tuckPaws ? pawTuckDuration : pawUntuckDuration);
    pawTuckLeft_ = dozing ? 0.0f : Approach(pawTuckLeft_, tuckPaws && tuckLeft_ ? 1.0f : 0.0f, tuckStep);
    pawTuckRight_ = dozing ? 0.0f : Approach(pawTuckRight_, tuckPaws && tuckRight_ ? 1.0f : 0.0f, tuckStep);
    const auto smooth = [](float v) { return v * v * (3.0f - 2.0f * v); };

    if (tailMotion_ > 0) animationTime_ += poseDt;
    const float t = animationTime_;
    constexpr float curlDuration = 2.2f;
    constexpr float blinkDuration = 0.16f;
    if (t > nextCurl_ + curlDuration) nextCurl_ = t + curlInterval_(random_);
    if (t > nextBlink_ + blinkDuration) nextBlink_ = t + blinkInterval_(random_);

    const float curlPhase = std::clamp((t - nextCurl_) / curlDuration, 0.0f, 1.0f);
    const float blinkPhase = std::clamp((t - nextBlink_) / blinkDuration, 0.0f, 1.0f);
    const float curl = std::sin(pi * curlPhase);
    // Now and then the tail ripples once or twice, instead of its usual swing and curl.
    if (awake && t >= nextTailPose_) {
        waveCycles_ = waveCycleCount_(random_);
        tailPoseStarted_ = t;
        nextTailPose_ = t + waveCycles_ * waveCycleDuration + waveFadeDuration + tailPoseInterval_(random_);
    }
    const float poseDuration = waveCycles_ * waveCycleDuration + waveFadeDuration;
    const float posePhase = (t - tailPoseStarted_) / poseDuration;
    float poseAmount = 0;
    if (posePhase > 0 && posePhase < 1) {
        const float edge = std::min(1.0f, std::min(posePhase / 0.18f, (1.0f - posePhase) / 0.4f));
        poseAmount = edge * edge * (3.0f - 2.0f * edge) * tailMotion_ * (1.0f - curl * curl);
    }
    float wavePhase = 6.2831853f * waveCycles_ * std::clamp(posePhase, 0.0f, 1.0f);
    if (!awake && !dozing && !naturalDeep && stirredAt_) {
        const float stir = std::chrono::duration<float>(now - *stirredAt_).count() / stirDuration;
        if (stir < 1.0f) {
            poseAmount = 0.65f * std::sin(pi * stir);
            wavePhase = 6.2831853f * stir;
            earTwitch = 0.75f * std::abs(std::sin(2.0f * pi * stir));
        }
    }
    const float swing = 0.53f * std::sin(1.84f * t) + 0.23f * std::sin(2.73f * t + 0.6f);
    const bool visiblePetting = petting_ && !sleepGame_;
    squint_ = Approach(squint_, visiblePetting ? 1.0f : 0.0f, poseDt / (visiblePetting ? petSquintClose : petSquintOpen));
    const float squint = squint_ * squint_ * (3.0f - 2.0f * squint_);
    const float blink = std::sin(pi * blinkPhase) * (1.0f - hunt) * (1.0f - squint);
    const float eyelid = std::max(alert_ * (1.0f - blink) * (1.0f - 0.93f * squint), 0.6f * smooth(peek_));
    float petSymbolAge = 0;
    if (petSymbolCount_ > 0) {
        petSymbolAge = std::chrono::duration<float>(now - petSymbolsStarted_).count();
        if (petSymbolAge >= petSymbolLifetime + (petSymbolCount_ - 1) * petSymbolStagger) petSymbolCount_ = 0;
    }
    // While the tail ripples, the ordinary swing eases down to half its reach.
    const auto peekTarget = peeking && guestRequest_->aimedPeek
        ? std::optional<Gdiplus::PointF>(guestRequest_->target) : std::nullopt;
    const bool playerHasCat = petting_ || playerHunting;
    const bool free = !playerHasCat && !attentionOnGuest_ && !dozing && peek_ == 0;
    grooveWeight_ = Approach(grooveWeight_, free ? 1.0f : 0.0f, dt / 0.25f);
    const float yielding = grooveWeight_ * (1.0f - hunt) * (1.0f - brace) * (1.0f - squint);
    return {gaze_, swing * (1.0f - 0.5f * poseAmount) * tailMotion_, curl * curl * tailMotion_ * alert_, eyelid,
            tailDirection, alert_,
            tailMotion_, dreamAge, visibleDreams, hunt, brace, tailTwitch, chatter_,
            chatterCode.empty() ? -1.0f : chatterAge_, earTwitch, chatterCode, squint, petSymbolAge,
            sleepGame_ ? 0 : petSymbolCount_,
            smooth(pawTuckLeft_), smooth(pawTuckRight_), poseAmount,
            wavePhase, petIsNote_, dozing && alert_ > 0, peekTarget,
            static_cast<float>(groove.nod * yielding), static_cast<float>(groove.tilt * yielding)};
}

} // namespace cat
