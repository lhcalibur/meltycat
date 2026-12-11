#pragma once

#include "cat_size.h"

#include "music.h"
#include "poof.h"
#include "skin_library.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

struct SkinText {
    const wchar_t* title;
    const wchar_t* dropHint;
    const wchar_t* chooseFile;
    const wchar_t* paste;
    const wchar_t* copyGuide;
    const wchar_t* guideCopied;
    const wchar_t* remove;
    const wchar_t* imported;
    const wchar_t* importFailed;
    const wchar_t* skinsPage;
    const wchar_t* accessoryFile;
};

struct UpdateText {
    const wchar_t* checkNow;
    const wchar_t* automatically;
    const wchar_t* availableFormat;
    const wchar_t* upToDateFormat;
    const wchar_t* newerFormat;
    const wchar_t* failed;
    const wchar_t* download;
    const wchar_t* later;
    const wchar_t* ok;

    std::wstring Available(std::wstring_view version) const;
    std::wstring UpToDate(std::wstring_view current) const;
    std::wstring Newer(std::wstring_view version, std::wstring_view current) const;
};

struct EncountersText {
    const wchar_t* title;
    const wchar_t* enable;
    const wchar_t* guest;
    const wchar_t* description;
    const wchar_t* off;
    const wchar_t* on;
    const wchar_t* idleGuest;
    const wchar_t* signalGuest;
    const wchar_t* noSignal;
    const wchar_t* lastSignal;
    const wchar_t* justNow;
    const wchar_t* minutesAgo;
    const wchar_t* copyGuide;
    const wchar_t* copied;
};

struct SettingsText {
    const wchar_t* menuTitle;
    const wchar_t* size;
    const wchar_t* language;
    const wchar_t* poof;
    std::array<const wchar_t*, 3> poofModes;
    const wchar_t* startup;
    const wchar_t* automatically;
    const wchar_t* colon;
};

class TrayMenu {
public:
    enum class Action { None, SkinChanged, ChangeSkin, OpenEncounters, OpenMusicPrivacy, OpenSettings, CheckForUpdates, Exit };

    explicit TrayMenu(const SkinLibrary& library);

    const Skin& ActiveSkin() const { return skin_; }
    const std::string& SkinId() const { return skinId_; }
    PoofMode PoofCloudMode() const { return poofMode_; }
    bool EncountersEnabled() const { return encountersEnabled_; }
    bool MusicEnabled() const { return musicEnabled_; }
    const SkinText& Text() const;
    const UpdateText& UpdateLabels() const;
    const EncountersText& EncountersLabels() const;
    SettingsText SettingsLabels() const;
    bool SetEncountersEnabled(bool enabled);
    std::wstring Language() const;
    std::size_t SelectedLanguage() const { return languageIndex_; }
    static std::size_t LanguageCount();
    static const wchar_t* LanguageName(std::size_t index);
    bool SetLanguage(std::size_t index);
    std::size_t SelectedPoofMode() const;
    void SetPoofMode(std::size_t index);
    int CatSize() const { return catSize_; }
    bool PreviewCatSize(int sliderPosition);
    void SaveCatSize();
    bool StartsWithWindows() const;
    void SetStartsWithWindows(bool enabled) const;
    bool AutoCheckUpdates() const { return autoCheckUpdates_; }
    std::optional<std::chrono::seconds> LastUpdateCheck() const { return lastUpdateCheck_; }
    void SetAutoCheckUpdates(bool enabled);
    void RecordUpdateCheck(std::chrono::seconds time);
    void RefreshStartupRegistration() const;
    bool SetSkin(std::string_view id);
    HMENU Create(std::wstring_view availableUpdate = {}, music::CaptureStatus musicStatus = music::CaptureStatus::Ready) const;
    Action Select(UINT command);

private:
    std::filesystem::path skinSettings_;
    std::filesystem::path catSizeSettings_;
    std::filesystem::path languageSettings_;
    std::filesystem::path poofSettings_;
    std::filesystem::path encountersSettings_;
    std::filesystem::path musicSettings_;
    std::filesystem::path autoUpdateSettings_;
    std::filesystem::path lastUpdateSettings_;
    const SkinLibrary& library_;
    std::string skinId_;
    Skin skin_;
    std::size_t languageIndex_;
    int catSize_ = cat_size::normal;
    int savedCatSize_ = cat_size::normal;
    PoofMode poofMode_ = PoofMode::Quiet;
    bool encountersEnabled_ = false;
    bool musicEnabled_ = false;
    bool autoCheckUpdates_ = true;
    std::optional<std::chrono::seconds> lastUpdateCheck_;
};
