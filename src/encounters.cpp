#include "encounters.h"
#include "skin_resources.h"

#include <shlobj.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>

namespace encounters {
namespace {

using namespace std::chrono_literals;
using namespace winrt::Windows::Data::Json;

constexpr std::size_t entryLimit = 256;
constexpr std::size_t candidateLimit = 64;
constexpr DWORD byteLimit = 4096;
constexpr auto readInterval = 2s;
constexpr float maxFrameSeconds = 0.1f;
constexpr std::int64_t unixEpochFileTicks = 116444736000000000LL;

JsonObject ParseObject(std::string_view json) {
    if (json.empty() || json.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) return nullptr;
    const auto size = static_cast<int>(json.size());
    const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, json.data(), size, nullptr, 0);
    if (!length) return nullptr;
    std::wstring unicode(static_cast<std::size_t>(length), L'\0');
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, json.data(), size, unicode.data(), length)) {
        return nullptr;
    }
    JsonObject object{nullptr};
    return JsonObject::TryParse(unicode, object) ? object : nullptr;
}

std::optional<WorkState> ParseState(std::wstring_view text) {
    if (text == L"working") return WorkState::Working;
    if (text == L"waiting") return WorkState::Waiting;
    return std::nullopt;
}

bool IsSource(std::wstring_view value) {
    return !value.empty() && value.size() <= 32 &&
           value.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789-") == std::wstring_view::npos;
}

bool IsSnapshotName(std::wstring_view name) {
    const auto dot = name.find(L'.');
    if (dot == std::wstring_view::npos || !IsSource(name.substr(0, dot)) || name.size() < dot + 7 ||
        name.substr(name.size() - 5) != L".json") return false;
    const auto instance = name.substr(dot + 1, name.size() - dot - 6);
    return instance.size() <= 64 && instance.find_first_not_of(
        L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") == std::wstring_view::npos;
}

std::uint64_t FileTicks(FILETIME time) {
    return (static_cast<std::uint64_t>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
}

std::optional<Snapshot> ParseSnapshot(const std::wstring& name, std::string_view bytes, WallClock::time_point now) {
    try {
        const auto dot = name.find(L'.');
        const std::wstring_view source(name.data(), dot);
        const std::wstring_view instance(name.data() + dot + 1, name.size() - dot - 6);
        const auto json = ParseObject(bytes);
        if (!json || json.GetNamedString(L"protocol") != L"meltycat-signal" ||
            json.GetNamedNumber(L"protocolVersion") != 1 || json.GetNamedString(L"source") != source ||
            json.GetNamedString(L"instance") != instance) return std::nullopt;
        const auto state = ParseState(json.GetNamedString(L"state"));
        const auto updated = ParseUtc(json.GetNamedString(L"updatedAt"));
        const auto ttl = json.GetNamedNumber(L"ttlSeconds");
        if (!state || !updated || !(ttl >= 10 && ttl <= 86400) || std::floor(ttl) != ttl ||
            *updated > now + 60s || now > *updated + std::chrono::seconds(static_cast<int>(ttl))) return std::nullopt;
        return Snapshot{name, std::wstring(source), *state};
    } catch (const winrt::hresult_error&) {
        return std::nullopt;
    }
}

std::optional<Snapshot> ReadSnapshot(const std::filesystem::path& directory, const std::wstring& name,
                                     WallClock::time_point now) {
    std::array<char, byteLimit> bytes{};
    DWORD read = 0;
    {
        const auto file = CreateFileW((directory / name).c_str(), GENERIC_READ,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                      OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (file == INVALID_HANDLE_VALUE) return std::nullopt;
        const winrt::handle handle{file};
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(handle.get(), &info) ||
            (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
            info.nFileSizeHigh != 0 || info.nFileSizeLow > byteLimit ||
            !ReadFile(handle.get(), bytes.data(), info.nFileSizeLow, &read, nullptr) || read != info.nFileSizeLow) {
            return std::nullopt;
        }
        LARGE_INTEGER finalSize{};
        if (!GetFileSizeEx(handle.get(), &finalSize) || finalSize.QuadPart != read) return std::nullopt;
    }
    return ParseSnapshot(name, std::string_view(bytes.data(), read), now);
}

std::filesystem::path LocalSignals() {
    PWSTR value = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &value))) return {};
    const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> path(value, CoTaskMemFree);
    return std::filesystem::path(path.get()) / L"meltycat" / L"signals";
}

} // namespace

std::optional<WallClock::time_point> ParseUtc(std::wstring_view text) {
    if (text.size() < 20 || text[4] != L'-' || text[7] != L'-' || text[10] != L'T' ||
        text[13] != L':' || text[16] != L':' || text.back() != L'Z') return std::nullopt;
    const auto digits = [text](std::size_t offset, std::size_t length) -> std::optional<WORD> {
        WORD value = 0;
        for (const wchar_t digit : text.substr(offset, length)) {
            if (digit < L'0' || digit > L'9') return std::nullopt;
            value = static_cast<WORD>(value * 10 + digit - L'0');
        }
        return value;
    };
    const auto year = digits(0, 4), month = digits(5, 2), day = digits(8, 2);
    const auto hour = digits(11, 2), minute = digits(14, 2), second = digits(17, 2);
    if (!year || !month || !day || !hour || !minute || !second) return std::nullopt;

    std::int64_t fraction = 0;
    if (text.size() != 20) {
        if (text[19] != L'.' || text.size() < 22) return std::nullopt;
        std::int64_t place = 1000000;
        for (const wchar_t digit : text.substr(20, text.size() - 21)) {
            if (digit < L'0' || digit > L'9') return std::nullopt;
            fraction += (digit - L'0') * place;
            place /= 10;
        }
    }
    const SYSTEMTIME utc{*year, *month, 0, *day, *hour, *minute, *second, 0};
    FILETIME ticks{};
    if (!SystemTimeToFileTime(&utc, &ticks)) return std::nullopt;
    using FileDuration = std::chrono::duration<std::int64_t, std::ratio<1, 10000000>>;
    const FileDuration sinceEpoch{static_cast<std::int64_t>(FileTicks(ticks)) - unixEpochFileTicks + fraction};
    return WallClock::time_point(std::chrono::duration_cast<WallClock::duration>(sinceEpoch));
}

namespace {

struct EncounterError {
    std::wstring message;
};

[[noreturn]] void Refuse(std::wstring_view path, std::wstring_view reason) {
    throw EncounterError{path.empty() ? std::wstring(reason) : std::wstring(path) + L": " + std::wstring(reason)};
}

std::wstring FieldPath(std::wstring_view prefix, std::wstring_view field) {
    return prefix.empty() ? std::wstring(field) : std::wstring(prefix) + L"." + std::wstring(field);
}

std::wstring IndexedPath(std::wstring_view path, uint32_t index) {
    return std::wstring(path) + L"[" + std::to_wstring(index) + L"]";
}

class EncounterFields {
public:
    explicit EncounterFields(JsonObject object, std::wstring path = {})
        : object_(std::move(object)), path_(std::move(path)) {}

    IJsonValue Get(std::wstring_view key) const { return object_.TryLookup(key); }
    std::wstring Path(std::wstring_view key) const { return FieldPath(path_, key); }

    IJsonValue Value(std::wstring_view key, JsonValueType type, std::wstring_view reason) const {
        const auto value = Get(key);
        if (!value || value.ValueType() != type) Refuse(Path(key), reason);
        return value;
    }

    std::wstring Text(std::wstring_view key) const {
        return std::wstring(Value(key, JsonValueType::String, L"expected a string").GetString());
    }

    double Number(std::wstring_view key, double low, double high) const {
        const auto value = Value(key, JsonValueType::Number, L"expected a number").GetNumber();
        if (!std::isfinite(value) || value < low || value > high) Refuse(Path(key), L"out of range");
        return value;
    }

    JsonObject Object(std::wstring_view key) const {
        return Value(key, JsonValueType::Object, L"expected an object").GetObject();
    }

    JsonArray Array(std::wstring_view key) const {
        return Value(key, JsonValueType::Array, L"expected an array").GetArray();
    }

private:
    JsonObject object_;
    std::wstring path_;
};

JsonObject ObjectAt(const JsonArray& array, uint32_t index, std::wstring_view path) {
    const auto item = array.GetAt(index);
    if (item.ValueType() != JsonValueType::Object) Refuse(path, L"expected an object");
    return item.GetObject();
}

double PairNumber(const JsonArray& array, uint32_t index, std::wstring_view path, double low, double high) {
    const auto entry = array.GetAt(index);
    if (entry.ValueType() != JsonValueType::Number) Refuse(IndexedPath(path, index), L"expected a number");
    const auto number = entry.GetNumber();
    if (!std::isfinite(number) || number < low || number > high) Refuse(IndexedPath(path, index), L"out of range");
    return number;
}

JsonArray Pair(const EncounterFields& fields, std::wstring_view key) {
    const auto list = fields.Array(key);
    if (list.Size() != 2) Refuse(fields.Path(key), L"expected a pair");
    return list;
}

SecondsRange ReadRange(const EncounterFields& fields, std::wstring_view key, double low = 0) {
    const auto list = Pair(fields, key);
    const auto path = fields.Path(key);
    constexpr auto high = std::numeric_limits<float>::max();
    const auto first = PairNumber(list, 0, path, low, high);
    const auto second = PairNumber(list, 1, path, first, high);
    return {static_cast<float>(first), static_cast<float>(second)};
}

IdleRules ReadIdleRules(const EncounterFields& idle) {
    const auto asleep = idle.Number(L"asleepSeconds", 0, std::numeric_limits<double>::max());
    const auto chance = idle.Number(L"chance", 0, 1);
    const auto rounds = Pair(idle, L"rounds");
    const auto path = idle.Path(L"rounds");
    const auto minimum = PairNumber(rounds, 0, path, 1, std::numeric_limits<int>::max());
    const auto maximum = PairNumber(rounds, 1, path, minimum, std::numeric_limits<int>::max());
    if (std::floor(minimum) != minimum) Refuse(IndexedPath(path, 0), L"expected a whole number");
    if (std::floor(maximum) != maximum) Refuse(IndexedPath(path, 1), L"expected a whole number");
    return {asleep, chance, static_cast<int>(minimum), static_cast<int>(maximum), ReadRange(idle, L"cooldownSeconds")};
}

Scene ReadCrab(const EncounterFields& trigger, const EncounterFields& moves) {
    Scene scene;
    constexpr auto maximum = std::numeric_limits<float>::max();
    constexpr auto positive = std::numeric_limits<float>::denorm_min();
    if (trigger.Get(L"signal")) {
        const EncounterFields signal(trigger.Object(L"signal"), L"trigger.signal");
        const auto sources = signal.Array(L"sources");
        if (!sources.Size()) Refuse(L"trigger.signal.sources", L"expected at least one source");
        for (uint32_t i = 0; i < sources.Size(); ++i) {
            const auto entry = sources.GetAt(i);
            if (entry.ValueType() != JsonValueType::String || !IsSource(entry.GetString())) {
                Refuse(IndexedPath(L"trigger.signal.sources", i), L"invalid source");
            }
            scene.sources.emplace_back(entry.GetString());
        }
        const auto states = signal.Array(L"states");
        if (!states.Size()) Refuse(L"trigger.signal.states", L"expected at least one state");
        for (uint32_t i = 0; i < states.Size(); ++i) {
            const auto entry = states.GetAt(i);
            const auto state = entry.ValueType() == JsonValueType::String ? ParseState(entry.GetString()) : std::nullopt;
            if (!state) Refuse(IndexedPath(L"trigger.signal.states", i), L"expected working or waiting");
            scene.states.push_back(*state);
        }
    }
    if (!scene.sources.empty() || trigger.Get(L"lingerSeconds")) {
        scene.linger = std::chrono::duration<double>(trigger.Number(L"lingerSeconds", 0, maximum));
    }
    if (trigger.Get(L"idle")) {
        scene.idle = ReadIdleRules(EncounterFields(trigger.Object(L"idle"), L"trigger.idle"));
    }
    if (scene.sources.empty() && !scene.idle) Refuse(L"trigger", L"expected a signal or idle state");
    const auto number = [&](std::wstring_view key, double min = 0, double max = std::numeric_limits<float>::max()) {
        return static_cast<float>(moves.Number(key, min, max));
    };
    scene.farDistance = number(L"farDistance");
    scene.nearDistance = number(L"nearDistance", -crabWidth);
    if (scene.farDistance <= scene.nearDistance) Refuse(L"choreography.farDistance", L"must exceed nearDistance");
    scene.wait = ReadRange(moves, L"waitSeconds");
    scene.step = ReadRange(moves, L"stepSeconds", positive);
    scene.pause = ReadRange(moves, L"pauseSeconds", positive);
    scene.dash = ReadRange(moves, L"dashSeconds", positive);
    scene.peekEvery = ReadRange(moves, L"peekEverySeconds", positive);
    scene.peek = ReadRange(moves, L"peekSeconds", positive);
    scene.approachSpeed = number(L"approachSpeed", positive);
    scene.dashChance = number(L"dashChance", 0, 1);
    scene.dashSpeed = number(L"dashSpeed", positive);
    scene.retreatSpeed = number(L"retreatSpeed", positive);
    scene.stare = number(L"stareSeconds");
    scene.react = number(L"reactSeconds");
    scene.settle = number(L"settleSeconds");
    scene.resume = number(L"resumeSeconds");
    return scene;
}

bool TextLength(std::wstring_view text, std::size_t min, std::size_t max) {
    // UTF-16 surrogate pairs encode one Unicode scalar.
    const auto length = static_cast<std::size_t>(std::count_if(text.begin(), text.end(), [](wchar_t c) {
        return c < 0xdc00 || c > 0xdfff;
    }));
    return length >= min && length <= max;
}

EncounterMetadata::Translations Translations(const EncounterFields& fields, std::wstring_view key,
                                             std::size_t limit, bool required) {
    constexpr std::wstring_view languages[]{L"en", L"zh-CN", L"zh-TW", L"ja", L"ko", L"es", L"fr", L"ru",
                                             L"th", L"vi", L"de", L"id", L"pt", L"tr", L"it"};
    const auto value = fields.Get(key);
    if (!value && !required) return {};
    if (!value) Refuse(key, L"required");
    const auto checked = [limit](const IJsonValue& entry, std::wstring_view path) {
        if (entry.ValueType() != JsonValueType::String) Refuse(path, L"expected a string");
        std::wstring text(entry.GetString());
        if (!TextLength(text, 1, limit)) Refuse(path, L"text length out of range");
        return text;
    };
    if (value.ValueType() == JsonValueType::String) return {{L"en", checked(value, key)}};
    if (value.ValueType() != JsonValueType::Object) Refuse(key, L"expected a string or language object");
    const auto object = value.GetObject();
    if (object.Size() > 32) Refuse(key, L"too many languages");
    EncounterMetadata::Translations result;
    for (const auto language : languages) {
        if (const auto entry = object.TryLookup(language)) {
            result.emplace(language, checked(entry, FieldPath(key, language)));
        }
    }
    if (result.empty()) Refuse(key, L"needs at least one known language");
    return result;
}

EncounterMetadata Metadata(const EncounterFields& fields, bool builtIn) {
    EncounterMetadata result;
    result.id = fields.Text(L"id");
    if (!IsEncounterId(result.id)) Refuse(L"id", L"expected lowercase letters, digits and dashes");
    if (!builtIn && (result.id == L"crab" || result.id == L"paper-ball")) {
        Refuse(L"id", L"belongs to a built-in encounter");
    }
    result.version = fields.Text(L"version");
    if (!TextLength(result.version, 1, 32)) Refuse(L"version", L"expected 1 to 32 characters");
    result.names = Translations(fields, L"name", 40, true);
    result.descriptions = Translations(fields, L"description", 400, false);
    result.author = fields.Text(L"author");
    if (!TextLength(result.author, 1, 64)) Refuse(L"author", L"expected 1 to 64 characters");
    if (fields.Get(L"homepage")) result.homepage = fields.Text(L"homepage");
    if (fields.Get(L"license")) result.license = fields.Text(L"license");
    if (!TextLength(result.homepage, 0, 200)) Refuse(L"homepage", L"expected at most 200 characters");
    if (!TextLength(result.license, 0, 64)) Refuse(L"license", L"expected at most 64 characters");
    return result;
}

std::optional<Gdiplus::Color> Paint(const EncounterFields& fields, std::wstring_view key) {
    if (!fields.Get(key)) return std::nullopt;
    const auto color = cat::ParsePaint(fields.Text(key));
    if (!color) Refuse(fields.Path(key), L"expected #RRGGBB or #RRGGBBAA");
    return color;
}

VectorAsset ReadVector(const EncounterFields& fields) {
    constexpr std::wstring_view path = L"assets[0]";
    if (fields.Get(L"look")) Refuse(fields.Path(L"look"), L"native looks are reserved for built-in encounters");
    VectorAsset result{fields.Text(L"id"), static_cast<float>(fields.Number(L"width", 1, 200)),
                       static_cast<float>(fields.Number(L"height", 1, 200)), {}};
    if (!IsEncounterId(result.id)) Refuse(fields.Path(L"id"), L"invalid asset id");
    const auto list = fields.Array(L"shapes");
    if (list.Size() < 1 || list.Size() > 16) Refuse(fields.Path(L"shapes"), L"expected 1 to 16 shapes");
    for (uint32_t i = 0; i < list.Size(); ++i) {
        const auto at = IndexedPath(FieldPath(path, L"shapes"), i);
        const EncounterFields shape(ObjectAt(list, i, at), at);
        std::wstring error;
        auto commands = cat::ParseVectorPath(shape.Text(L"path"), error);
        if (!commands) Refuse(shape.Path(L"path"), error);
        const auto fill = Paint(shape, L"fill");
        const auto stroke = Paint(shape, L"stroke");
        if (!fill && !stroke) Refuse(at, L"needs a fill or a stroke");
        const float line = shape.Get(L"lineWidth") ? static_cast<float>(shape.Number(L"lineWidth", 0, 20)) : 1;
        result.shapes.push_back({std::move(*commands), fill, stroke, line});
    }
    return result;
}

Ease ReadEase(const EncounterFields& fields) {
    if (!fields.Get(L"ease")) return Ease::Linear;
    const auto text = fields.Text(L"ease");
    if (text == L"linear") return Ease::Linear;
    if (text == L"in") return Ease::In;
    if (text == L"out") return Ease::Out;
    if (text == L"inOut") return Ease::InOut;
    Refuse(fields.Path(L"ease"), L"expected linear, in, out or inOut");
}

std::optional<GuestRequest> ReadCue(const EncounterFields& fields) {
    const auto action = fields.Text(L"cat");
    if (action == L"attend") {
        const auto level = fields.Number(L"level", 0, 2);
        if (level == 0) return GuestRequest::AttendZero;
        if (level == 1) return GuestRequest::AttendOne;
        if (level == 2) return GuestRequest::AttendTwo;
        Refuse(fields.Path(L"level"), L"expected 0, 1 or 2");
    }
    if (action == L"doze") return GuestRequest::Doze;
    if (action == L"peek") return GuestRequest::Peek;
    if (action == L"release") return std::nullopt;
    Refuse(fields.Path(L"cat"), L"unknown cat cue");
}

ScriptedEncounter ReadScripted(const JsonArray& assets, const EncounterFields& moves) {
    ScriptedEncounter result;
    if (assets && assets.Size()) {
        result.asset = ReadVector(EncounterFields(ObjectAt(assets, 0, L"assets[0]"), L"assets[0]"));
    }
    const auto list = moves.Array(L"sequence");
    constexpr std::wstring_view path = L"choreography.sequence";
    if (list.Size() < 1 || list.Size() > 64) Refuse(path, L"expected 1 to 64 entries");
    for (uint32_t i = 0; i < list.Size(); ++i) {
        const auto at = IndexedPath(path, i);
        const EncounterFields entry(ObjectAt(list, i, at), at);
        const double time = entry.Number(L"at", 0, 30);
        if (time < result.duration) Refuse(entry.Path(L"at"), L"entries must be in time order");
        result.duration = time;
        const bool key = static_cast<bool>(entry.Get(L"asset"));
        const bool cue = static_cast<bool>(entry.Get(L"cat"));
        if (key == cue) Refuse(at, L"expected exactly one of asset or cat");
        if (cue) {
            result.cues.push_back({time, ReadCue(entry)});
            continue;
        }
        if (!result.asset || entry.Text(L"asset") != result.asset->id) {
            Refuse(entry.Path(L"asset"), L"unknown asset");
        }
        const float x = static_cast<float>(entry.Number(L"x", -400, 400));
        const float y = static_cast<float>(entry.Number(L"y", -400, 400));
        const float opacity = entry.Get(L"opacity") ? static_cast<float>(entry.Number(L"opacity", 0, 1)) : 1;
        const float rotation = entry.Get(L"rotation")
            ? static_cast<float>(entry.Number(L"rotation", -3600, 3600)) : 0;
        result.keys.push_back({time, {x, y, opacity, rotation}, ReadEase(entry)});
    }
    if (result.keys.empty()) return result;

    float halfWidth = result.asset->width / 2;
    float halfHeight = result.asset->height / 2;
    if (std::any_of(result.keys.begin(), result.keys.end(), [](const AssetKey& key) {
        return key.position.rotation != 0;
    })) {
        halfWidth = halfHeight = std::hypot(halfWidth, halfHeight);
    }
    for (const auto& key : result.keys) {
        const auto& position = key.position;
        result.left = std::max(result.left, halfWidth - position.x);
        result.top = std::max(result.top, halfHeight - position.y);
        result.right = std::max(result.right, position.x + halfWidth);
        result.bottom = std::max(result.bottom, position.y + halfHeight);
    }
    return result;
}

std::wstring_view Localized(const EncounterMetadata::Translations& table, std::wstring_view language) {
    if (const auto it = table.find(language); it != table.end()) return it->second;
    if (const auto it = table.find(L"en"); it != table.end()) return it->second;
    return table.empty() ? std::wstring_view{} : std::wstring_view(table.begin()->second);
}

} // namespace

std::wstring_view EncounterMetadata::Name(std::wstring_view language) const { return Localized(names, language); }

std::wstring_view EncounterMetadata::Description(std::wstring_view language) const {
    return Localized(descriptions, language);
}

bool IsEncounterId(std::wstring_view id) {
    return !id.empty() && id.size() <= 40 && id.front() != L'-' &&
           id.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789-") == std::wstring_view::npos;
}

std::optional<EncounterFile> ParseEncounter(std::string_view bytes, std::wstring& error, bool builtIn) {
    try {
        if (bytes.size() > maxEncounterBytes) Refuse(L"", L"file too large: over 64 KB");
        const auto root = ParseObject(bytes);
        if (!root) Refuse(L"", L"not a UTF-8 JSON object");
        const EncounterFields fields(root);
        if (fields.Text(L"format") != L"meltycat-encounter") Refuse(L"format", L"expected meltycat-encounter");
        const double version = fields.Number(L"formatVersion", 1, std::numeric_limits<double>::max());
        if (std::floor(version) != version) Refuse(L"formatVersion", L"expected a whole number");
        if (version > 1) Refuse(L"formatVersion", L"needs a newer MeltyCat");
        EncounterFile result;
        result.metadata = Metadata(fields, builtIn);
        const auto trigger = fields.Object(L"trigger");
        const EncounterFields triggerFields(trigger, L"trigger");
        const bool event = trigger.HasKey(L"event");
        const bool state = trigger.HasKey(L"signal") || trigger.HasKey(L"idle") || trigger.HasKey(L"lingerSeconds");
        if (event && state) Refuse(L"trigger", L"expected an event or a state");
        if (event && triggerFields.Text(L"event") != L"trash") Refuse(L"trigger.event", L"needs a newer MeltyCat");
        if (!event && (!state || !builtIn)) Refuse(L"trigger", L"expected a trash event");

        const auto choreography = fields.Object(L"choreography");
        const EncounterFields moves(choreography, L"choreography");
        const auto style = moves.Text(L"style");
        if (style == L"wait-and-go") Refuse(L"choreography.style", L"needs a newer MeltyCat");
        if (style != L"scripted" && (style != L"back-and-forth" || !builtIn)) {
            Refuse(L"choreography.style", L"expected scripted");
        }
        const auto assets = fields.Get(L"assets") ? fields.Array(L"assets") : JsonArray{nullptr};
        if (assets && assets.Size() > 1) Refuse(L"assets", L"at most one asset is supported");
        if (style == L"scripted") {
            if (!event) Refuse(L"trigger", L"scripted encounters need a trash event");
            result.scripted = ReadScripted(assets, moves);
            return result;
        }

        if (event) Refuse(L"trigger", L"back-and-forth encounters need a state");
        if (moves.Text(L"pattern") != L"sneak") Refuse(L"choreography.pattern", L"expected sneak");
        if (!assets || assets.Size() != 1) Refuse(L"assets", L"expected one native asset");
        const EncounterFields asset(ObjectAt(assets, 0, L"assets[0]"), L"assets[0]");
        if (!IsEncounterId(asset.Text(L"id"))) Refuse(L"assets[0].id", L"invalid asset id");
        if (asset.Text(L"look") != L"crab") Refuse(L"assets[0].look", L"expected crab");
        result.crab = ReadCrab(triggerFields, moves);
        return result;
    } catch (const EncounterError& failure) {
        error = failure.message;
    } catch (const winrt::hresult_error&) {
        error = L"invalid Encounter JSON";
    }
    return std::nullopt;
}

std::optional<IdleRules> ParseIdleRules(std::string_view bytes) {
    try {
        const auto idle = ParseObject(bytes);
        return idle ? std::optional<IdleRules>(ReadIdleRules(EncounterFields(idle))) : std::nullopt;
    } catch (const EncounterError&) {
        return std::nullopt;
    } catch (const winrt::hresult_error&) {
        return std::nullopt;
    }
}

std::optional<Scene> ParseScene(std::string_view bytes) {
    std::wstring error;
    auto encounter = ParseEncounter(bytes, error, true);
    return encounter ? std::move(encounter->crab) : std::nullopt;
}

std::optional<EncounterFile> LoadBuiltInEncounter(int resourceId) {
    const auto resource = FindResourceW(nullptr, MAKEINTRESOURCEW(resourceId), RT_RCDATA);
    if (!resource) return std::nullopt;
    const auto handle = LoadResource(nullptr, resource);
    const auto* bytes = handle ? static_cast<const char*>(LockResource(handle)) : nullptr;
    if (!bytes) return std::nullopt;
    std::wstring error;
    return ParseEncounter(std::string_view(bytes, SizeofResource(nullptr, resource)), error, true);
}

std::optional<Scene> LoadCrabScene() {
    auto encounter = LoadBuiltInEncounter(ID_CRAB_ENCOUNTER);
    return encounter ? std::move(encounter->crab) : std::nullopt;
}

SignalReader::SignalReader(std::filesystem::path directory) : directory_(std::move(directory)) {}

void SignalReader::LogLimit() {
    if (loggedLimit_) return;
    loggedLimit_ = true;
    OutputDebugStringW(L"MeltyCat: Encounters reader scan reached a directory or candidate limit.\n");
}

void SignalReader::LogInvalid(const std::wstring& name) {
    if (invalid_.size() < entryLimit && invalid_.insert(name).second) {
        OutputDebugStringW(L"MeltyCat: Encounters ignored an unreadable, invalid or expired signal.\n");
    }
}

std::vector<Snapshot> SignalReader::Read(WallClock::time_point now) {
    struct Candidate { std::wstring name; std::uint64_t modified; };
    std::vector<Candidate> candidates;
    if (directory_.empty()) return {};
    WIN32_FIND_DATAW item{};
    const HANDLE first = FindFirstFileExW((directory_ / L"*").c_str(), FindExInfoBasic, &item,
                                         FindExSearchNameMatch, nullptr, 0);
    if (first == INVALID_HANDLE_VALUE) return {};
    {
        const std::unique_ptr<void, decltype(&FindClose)> search(first, FindClose);
        std::size_t enumerated = 0;
        do {
            const std::wstring_view name(item.cFileName);
            if (name == L"." || name == L"..") continue;
            if (IsSnapshotName(name) && !(item.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
                candidates.push_back({std::wstring(name), FileTicks(item.ftLastWriteTime)});
            }
            if (++enumerated == entryLimit) {
                LogLimit();
                break;
            }
        } while (FindNextFileW(search.get(), &item));
    }
    std::sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) {
        return a.modified == b.modified ? a.name < b.name : a.modified > b.modified;
    });
    if (candidates.size() > candidateLimit) {
        candidates.resize(candidateLimit);
        LogLimit();
    }
    std::vector<Snapshot> result;
    for (const auto& candidate : candidates) {
        if (auto snapshot = ReadSnapshot(directory_, candidate.name, now)) result.push_back(std::move(*snapshot));
        else LogInvalid(candidate.name);
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) { return a.name < b.name; });
    return result;
}

void Trigger::Update(const Scene& scene, const std::vector<Snapshot>& snapshots, Clock::time_point now) {
    const auto match = std::find_if(snapshots.begin(), snapshots.end(), [&](const auto& snapshot) {
        return std::find(scene.sources.begin(), scene.sources.end(), snapshot.source) != scene.sources.end() &&
               std::find(scene.states.begin(), scene.states.end(), snapshot.state) != scene.states.end();
    });
    if (match != snapshots.end()) {
        missingSince_.reset();
        source_ = match->source;
    } else if (!source_.empty() && !missingSince_) {
        missingSince_ = now;
    }
}

Presence Trigger::State(const Scene& scene, Clock::time_point now) const {
    if (!source_.empty() && !missingSince_) return Presence::Present;
    return missingSince_ && now - *missingSince_ < scene.linger ? Presence::Lingering : Presence::Absent;
}

void IdleTrigger::ResetVisit(bool firstCertain) {
    cooldown_ = 0;
    roundsLeft_ = 0;
    rolled_ = false;
    certain_ = firstCertain;
}

void IdleTrigger::Observe(double elapsed, bool asleep, bool guestOut, bool reduceMotion) {
    if (asleep && asleep_) asleepFor_ += elapsed;
    if (!asleep) {
        asleepFor_ = 0;
        rolled_ = false;
        roundsLeft_ = std::min(roundsLeft_, 1);
    }
    asleep_ = asleep;
    if (reduceMotion) roundsLeft_ = 0;
    if (guestOut) cooldown_ = std::max(0.0, cooldown_ - elapsed);
}

bool IdleTrigger::Ready(const IdleRules& rules, Presence signal, bool guestOut, bool fits, bool reduceMotion) const {
    return asleep_ && asleepFor_ >= rules.asleepSeconds && !rolled_ && !Visiting() &&
           signal == Presence::Absent && guestOut && fits && !reduceMotion && cooldown_ == 0;
}

void IdleTrigger::Roll(int rounds) {
    rolled_ = true;
    certain_ = false;
    roundsLeft_ = rounds;
}

void IdleTrigger::RoundEnded() { roundsLeft_ = std::max(0, roundsLeft_ - 1); }

void IdleTrigger::Left(double cooldown) {
    cooldown_ = cooldown;
    rolled_ = false;
}

void Runtime::SetEnabled(bool enabled, bool userInitiated) {
    if (enabled_ == enabled) return;
    enabled_ = enabled;
    trigger_ = {};
    lastFrame_.reset();
    nextRead_.reset();
    reader_.reset();
    choreography_.reset();
    lastSignalAt_.reset();
    lastSignalSource_.clear();
    idle_.ResetVisit(enabled && userInitiated);
    idleRandom_.reset();
    guestVisible_ = false;
    scene_ = enabled ? LoadCrabScene() : std::nullopt;
    if (scene_) {
        if (!scene_->sources.empty()) reader_.emplace(signalDirectory_ ? *signalDirectory_ : LocalSignals());
        if (scene_->idle) idleRandom_.emplace(std::random_device{}());
        choreography_.emplace();
    }
}

void Runtime::SetPaused(bool paused) {
    if (paused_ == paused) return;
    paused_ = paused;
    lastUpdate_.reset();
    lastFrame_.reset();
    nextRead_.reset();
    if (paused) guestVisible_ = false;
}

GuestFrame Runtime::Frame(Clock::time_point now, std::optional<float> room, bool reduceMotion,
                          CatResponse cat, bool stageFree) {
    if (paused_) return {};
    const auto activeElapsed = lastUpdate_ ? now - *lastUpdate_ : Clock::duration::zero();
    const double activeSeconds = std::chrono::duration<double>(activeElapsed).count();
    activeClock_ += activeElapsed;
    lastUpdate_ = now;
    const bool guestOut = !choreography_ || choreography_->Hidden();
    const bool interrupted = !guestOut && cat.sleepInterrupted;
    if (interrupted) {
        choreography_->Interrupt(!cat.musicInterrupted);
        idle_.Interrupt();
    }
    idle_.Observe(activeSeconds, cat.asleep || idle_.Visiting(), guestOut, reduceMotion);
    if (!scene_) return {};
    if (reader_ && (!nextRead_ || now >= *nextRead_)) {
        const auto snapshots = reader_->Read(WallClock::now());
        trigger_.Update(*scene_, snapshots, activeClock_);
        if (!snapshots.empty()) {
            lastSignalAt_ = now;
            lastSignalSource_ = trigger_.State(*scene_, activeClock_) == Presence::Present
                ? trigger_.Source() : snapshots.front().source;
        }
        nextRead_ = now + readInterval;
    }
    if (!stageFree) {
        lastFrame_.reset();
        guestVisible_ = false;
        return {};
    }
    const auto signal = trigger_.State(*scene_, activeClock_);
    const bool fits = room && *room >= scene_->nearDistance;
    if (cat.deepAsleep && scene_->idle && idle_.Ready(*scene_->idle, signal, guestOut, fits, reduceMotion)) {
        const auto& rules = *scene_->idle;
        const bool hit = idle_.Certain() || std::bernoulli_distribution(rules.chance)(*idleRandom_);
        idle_.Roll(hit ? std::uniform_int_distribution(rules.minimumRounds, rules.maximumRounds)(*idleRandom_) : 0);
    }
    const float elapsed = !interrupted && lastFrame_ && fits
        ? std::chrono::duration<float>(now - *lastFrame_).count() : 0;
    lastFrame_ = fits ? std::optional<Clock::time_point>(now) : std::nullopt;
    const bool finishAfterRound = idle_.LastRound() && signal == Presence::Absent;
    const auto wanted = !guestOut || cat.deepAsleep
        ? (idle_.Visiting() ? Presence::Present : signal)
        : Presence::Absent;
    auto frame = choreography_->Advance(*scene_, wanted,
                                        room, reduceMotion, cat, std::min(elapsed, maxFrameSeconds), finishAfterRound);
    if (choreography_->RoundEnded()) idle_.RoundEnded();
    if (scene_->idle && !guestOut && choreography_->Hidden()) {
        const auto range = scene_->idle->cooldown;
        idle_.Left(std::uniform_real_distribution<double>(range.minimum, range.maximum)(*idleRandom_));
    }
    guestVisible_ = frame.visible;
    return frame;
}

VisitStatus Runtime::Status(Clock::time_point now) const {
    using Kind = VisitStatus::Kind;
    if (!enabled_) return {};
    VisitStatus status;
    status.kind = Kind::On;
    if (guestVisible_ && scene_) {
        const auto signal = trigger_.State(*scene_, activeClock_);
        if (signal == Presence::Present || (signal == Presence::Lingering && !idle_.Visiting())) {
            status.kind = Kind::SignalGuest;
            status.guestSource = trigger_.Source();
        } else if (idle_.Visiting()) {
            status.kind = Kind::IdleGuest;
        }
    }
    if (lastSignalAt_) {
        status.lastSignalSource = lastSignalSource_;
        status.lastSignalAge = std::chrono::duration_cast<std::chrono::minutes>(now - *lastSignalAt_);
    }
    return status;
}
} // namespace encounters
