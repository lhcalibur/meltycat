#pragma once

#include "encounters.h"

#include <memory>

namespace encounters {

inline constexpr wchar_t encounterExtension[] = L".meltyencounter";
using InstalledEncounter = std::shared_ptr<const EncounterFile>;

class Library {
public:
    Library();
    Library(std::filesystem::path directory, std::filesystem::path settings);

    const std::vector<InstalledEncounter>& Entries() const { return entries_; }
    InstalledEncounter Find(std::wstring_view id) const;
    const InstalledEncounter& FirstTrashListener() const { return trashListener_; }
    bool Enabled(std::wstring_view id) const { return enabled_.find(id) != enabled_.end(); }
    bool SetEnabled(std::wstring_view id, bool on);
    bool Save(const EncounterFile& encounter, std::string_view bytes, bool update, std::wstring& error);
    bool Remove(std::wstring_view id, std::wstring& error);

private:
    using EnabledIds = std::set<std::wstring, std::less<>>;
    bool WriteEnabled(const EnabledIds& ids) const;
    void Reload();
    void RefreshTrashListener();
    std::filesystem::path Path(std::wstring_view id) const;

    std::filesystem::path directory_, settings_;
    std::vector<InstalledEncounter> builtIns_, entries_;
    EnabledIds enabled_;
    InstalledEncounter trashListener_;
};

bool IsEncounterFile(const std::filesystem::path& path);
std::optional<std::string> ReadEncounterFile(const std::filesystem::path& path, std::wstring& error);

} // namespace encounters
