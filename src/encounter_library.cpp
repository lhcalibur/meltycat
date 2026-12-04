#include "encounter_library.h"
#include "skin_library.h"
#include "skin_resources.h"

#include <shlobj.h>
#include <winrt/base.h>

#include <algorithm>
#include <fstream>

namespace encounters {
namespace {

std::filesystem::path RoamingEncounters() {
    PWSTR path = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &path))) return {};
    const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> folder(path, CoTaskMemFree);
    return std::filesystem::path(folder.get()) / L"meltycat" / L"encounters";
}

std::filesystem::path SettingsPath() {
    const auto executable = ExecutablePath();
    return executable.empty() ? std::filesystem::path{} : executable.parent_path() / L"meltycat-encounters-enabled.txt";
}

// The id grammar also permits names like "con". Use verbatim absolute paths for library files.
std::filesystem::path LiteralPath(const std::filesystem::path& path) {
    if (!path.is_absolute() || path.native().compare(0, 4, L"\\\\?\\") == 0) return path;
    const auto native = std::filesystem::path(path).make_preferred().native();
    if (native.compare(0, 2, L"\\\\") == 0) return L"\\\\?\\UNC\\" + native.substr(2);
    return L"\\\\?\\" + native;
}

bool AtomicWrite(const std::filesystem::path& path, std::string_view bytes, bool replace) {
    auto temporary = path;
    temporary += L".tmp";
    const HANDLE file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool saved = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
                       written == bytes.size() && FlushFileBuffers(file);
    CloseHandle(file);
    const DWORD flags = MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0);
    if (saved && MoveFileExW(temporary.c_str(), path.c_str(), flags)) return true;
    DeleteFileW(temporary.c_str());
    return false;
}

bool BuiltInId(std::wstring_view id) {
    return id == L"crab" || id == L"paper-ball";
}

} // namespace

bool IsEncounterFile(const std::filesystem::path& path) {
    return CompareStringOrdinal(path.extension().c_str(), -1, encounterExtension, -1, TRUE) == CSTR_EQUAL;
}

std::optional<std::string> ReadEncounterFile(const std::filesystem::path& path, std::wstring& error) {
    const auto file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                                  OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        error = L"couldn't open the file";
        return std::nullopt;
    }
    const winrt::handle handle(file);
    BY_HANDLE_FILE_INFORMATION info{};
    if (GetFileType(file) != FILE_TYPE_DISK || !GetFileInformationByHandle(file, &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
        error = L"expected a regular file";
        return std::nullopt;
    }
    if (info.nFileSizeHigh || info.nFileSizeLow > maxEncounterBytes) {
        error = L"file too large: over 64 KB";
        return std::nullopt;
    }
    std::string bytes(info.nFileSizeLow, '\0');
    DWORD length = 0;
    if (!ReadFile(file, bytes.data(), info.nFileSizeLow, &length, nullptr) || length != bytes.size()) {
        error = L"couldn't read the file";
        return std::nullopt;
    }
    return bytes;
}

Library::Library() : Library(RoamingEncounters(), SettingsPath()) {}

Library::Library(std::filesystem::path directory, std::filesystem::path settings)
    : directory_(LiteralPath(directory)), settings_(std::move(settings)) {
    for (const auto resource : {ID_CRAB_ENCOUNTER, ID_PAPER_BALL}) {
        if (auto encounter = LoadBuiltInEncounter(resource)) {
            builtIns_.push_back(std::make_shared<EncounterFile>(std::move(*encounter)));
        }
    }
    std::ifstream input(settings_, std::ios::binary);
    for (std::string line; std::getline(input, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::wstring id(line.begin(), line.end());
        if (id != L"crab" && IsEncounterId(id)) enabled_.insert(id);
    }
    Reload();
}

std::filesystem::path Library::Path(std::wstring_view id) const {
    return directory_ / (std::wstring(id) + encounterExtension);
}

void Library::Reload() {
    entries_ = builtIns_;
    if (directory_.empty()) {
        RefreshTrashListener();
        return;
    }
    std::error_code ec;
    for (std::filesystem::directory_iterator it(directory_, ec), end; !ec && it != end; it.increment(ec)) {
        const auto& path = it->path();
        if (path.extension() != encounterExtension) continue;
        const auto id = path.stem().native();
        if (!IsEncounterId(id) || BuiltInId(id)) continue;
        std::wstring error;
        const auto bytes = ReadEncounterFile(path, error);
        auto encounter = bytes ? ParseEncounter(*bytes, error) : std::nullopt;
        if (encounter && encounter->metadata.id == id) {
            entries_.push_back(std::make_shared<EncounterFile>(std::move(*encounter)));
        }
    }
    std::sort(entries_.begin() + builtIns_.size(), entries_.end(), [](const auto& a, const auto& b) {
        return a->metadata.id < b->metadata.id;
    });
    RefreshTrashListener();
}

InstalledEncounter Library::Find(std::wstring_view id) const {
    const auto it = std::find_if(entries_.begin(), entries_.end(), [id](const auto& entry) {
        return entry->metadata.id == id;
    });
    return it == entries_.end() ? nullptr : *it;
}

void Library::RefreshTrashListener() {
    const auto it = std::find_if(entries_.begin(), entries_.end(), [&](const auto& entry) {
        return entry->scripted && Enabled(entry->metadata.id);
    });
    trashListener_ = it == entries_.end() ? nullptr : *it;
}

bool Library::WriteEnabled(const EnabledIds& ids) const {
    if (settings_.empty()) return false;
    std::string bytes;
    for (const auto& id : ids) {
        bytes += winrt::to_string(winrt::hstring(id));
        bytes.push_back('\n');
    }
    return AtomicWrite(settings_, bytes, true);
}

bool Library::SetEnabled(std::wstring_view id, bool on) {
    if (id == L"crab" || !Find(id)) return false;
    if (Enabled(id) == on) return true;
    auto ids = enabled_;
    if (on) ids.emplace(id);
    else ids.erase(std::wstring(id));
    if (!WriteEnabled(ids)) return false;
    enabled_ = std::move(ids);
    RefreshTrashListener();
    return true;
}

bool Library::Save(const EncounterFile& encounter, std::string_view bytes, bool update, std::wstring& error) {
    const auto& id = encounter.metadata.id;
    if (!IsEncounterId(id) || BuiltInId(id) || !encounter.scripted || update != static_cast<bool>(Find(id))) {
        error = L"id: the library changed";
        return false;
    }
    std::error_code folderError;
    if (!directory_.empty()) std::filesystem::create_directories(directory_, folderError);
    if (directory_.empty() || folderError) {
        error = L"couldn't create the encounters folder";
        return false;
    }
    const auto path = Path(id);
    if (!AtomicWrite(path, bytes, update)) {
        error = L"couldn't save the encounter file";
        return false;
    }
    if (!update && !Enabled(id)) {
        auto ids = enabled_;
        ids.insert(id);
        if (!WriteEnabled(ids)) {
            const bool rolledBack = DeleteFileW(path.c_str()) != FALSE;
            error = rolledBack ? L"couldn't save the encounter switch"
                               : L"couldn't save the switch or roll back the new file";
            Reload();
            return false;
        }
        enabled_ = std::move(ids);
    }
    Reload();
    return true;
}

bool Library::Remove(std::wstring_view id, std::wstring& error) {
    if (!IsEncounterId(id) || BuiltInId(id) || !Find(id)) {
        error = L"id: no imported encounter";
        return false;
    }
    const auto path = Path(id);
    auto staged = path;
    staged += L".remove.tmp";
    if (!MoveFileExW(path.c_str(), staged.c_str(), MOVEFILE_WRITE_THROUGH)) {
        error = L"couldn't remove the encounter file";
        return false;
    }
    auto ids = enabled_;
    ids.erase(std::wstring(id));
    if (Enabled(id) && !WriteEnabled(ids)) {
        const bool restored = MoveFileExW(staged.c_str(), path.c_str(), MOVEFILE_WRITE_THROUGH) != FALSE;
        error = restored ? L"couldn't save the encounter switch"
                         : L"couldn't save the switch or restore the file from .remove.tmp";
        Reload();
        return false;
    }
    if (!DeleteFileW(staged.c_str())) {
        const bool restored = MoveFileExW(staged.c_str(), path.c_str(), MOVEFILE_WRITE_THROUGH) != FALSE;
        const bool settingsRestored = !Enabled(id) || WriteEnabled(enabled_);
        error = restored && settingsRestored ? L"couldn't delete the encounter file"
                                             : L"couldn't delete the encounter file or fully restore the library";
        if (!settingsRestored) enabled_ = std::move(ids);
        Reload();
        return false;
    }
    enabled_ = std::move(ids);
    Reload();
    return true;
}

} // namespace encounters
