#include "../src/cat.h"

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

namespace {

using cat::Pose;
using cat::SkinSpec;
using winrt::Windows::Data::Json::JsonObject;

void Check(bool condition, std::string_view label, int& failures) {
    if (!condition) std::cout << "FAIL " << label << '\n';
    failures += !condition;
}

std::vector<BYTE> Render(const Pose& pose, const SkinSpec& skin, int extraTop = 0) {
    const int rows = cat::height + cat::topPadding + extraTop;
    constexpr int stride = cat::width * 4;
    std::vector<BYTE> pixels(rows * stride);
    Gdiplus::Bitmap bitmap(cat::width, rows, stride, PixelFormat32bppPARGB, pixels.data());
    Gdiplus::Graphics graphics(&bitmap);
    graphics.TranslateTransform(0, float(cat::topPadding + extraTop));
    cat::Draw(graphics, pose, skin, float(cat::topPadding));
    return pixels;
}

auto RenderTrayIcon(const SkinSpec& skin) {
    constexpr int size = 32;
    constexpr int stride = size * 4;
    std::array<BYTE, size * stride> pixels{};
    Gdiplus::Bitmap bitmap(size, size, stride, PixelFormat32bppPARGB, pixels.data());
    {
        Gdiplus::Graphics graphics(&bitmap);
        cat::DrawTrayIcon(graphics, skin);
    }
    return pixels;
}

void CheckFixture(const char* filename, int& failures) {
    const auto path = std::filesystem::path("tests/skins") / filename;
    std::ifstream file(path, std::ios::binary);
    const std::string bytes(std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{});
    std::wstring error;
    const auto skin = cat::ParseSkin(bytes, error);
    if (!skin) {
        Check(false, filename, failures);
        std::wcerr << error << L'\n';
        return;
    }
    const auto items = JsonObject::Parse(winrt::to_hstring(bytes)).GetNamedArray(L"accessories");
    Check(!skin->accessories.empty() && skin->accessories.size() == items.Size(), "accessory count", failures);
    for (unsigned int i = 0; i < items.Size() && i < skin->accessories.size(); ++i) {
        const auto raw = items.GetObjectAt(i);
        const auto& accessory = skin->accessories[i];
        const auto part = raw.GetNamedString(L"part");
        Check(accessory.front == (raw.GetNamedString(L"layer", L"front") != L"back"), "layer", failures);
        if (part == L"tail") {
            Check(accessory.mark.part == cat::Part::Tail &&
                  accessory.at == std::clamp(raw.GetNamedNumber(L"at", 20), 0.0, 24.0), "tail segment", failures);
        }
        if (part == L"head") {
            Check(accessory.mark.part == cat::Part::Head && accessory.mark.onHead == !raw.HasKey(L"depth"),
                  "head surface", failures);
        }
        Check(accessory.mark.dome.has_value() == raw.HasKey(L"dome"), "dome presence", failures);
        if (accessory.mark.dome && raw.HasKey(L"dome")) {
            const auto dome = raw.GetNamedObject(L"dome");
            std::optional<float> expectedBase;
            if (dome.HasKey(L"base")) expectedBase = static_cast<float>(dome.GetNamedNumber(L"base"));
            Check(accessory.mark.dome->base == expectedBase, "dome base", failures);
        }
    }
    auto bare = *skin;
    bare.accessories.clear();
    Check(RenderTrayIcon(*skin) == RenderTrayIcon(bare), "tray icon draws the bare head", failures);
    const Pose awake{{56, 53}, 0, 0, 1, 1, 1, 1, 0, 0};
    auto left = awake;
    left.cursor = {-100, 53};
    auto right = awake;
    right.cursor = {220, 53};
    auto down = awake;
    down.cursor = {56, 220};
    auto hunt = awake;
    hunt.hunt = 1;
    hunt.brace = 1;
    hunt.cursor = {120, -40};
    for (const auto& pose : {awake, left, right, down, hunt}) {
        Check(Render(pose, *skin) != Render(pose, bare), "accessories change the rendered pixels", failures);
    }
    if (std::string_view(filename) == "christmas-orange.meltycat") {
        constexpr int extraTop = 32;
        const auto dressed = Render(hunt, *skin, extraTop);
        const auto undressed = Render(hunt, bare, extraTop);
        const auto end = dressed.begin() + extraTop * cat::width * 4;
        Check(std::equal(dressed.begin(), end, undressed.begin()), "Santa hat fits the hunting window", failures);
    }
    std::cout << "Checked " << filename << '\n';
}

void CheckValidation(int& failures) {
    const auto parse = [](std::string_view fields, std::wstring& error) {
        constexpr std::string_view start =
            R"({"formatVersion":1,"name":"Accessory test","body":"shorthair","palette":{"coat":"#202020","iris":"#00FF00"},"outfit":{},"accessories":[{"outfit":true,"color":"#FF0000","path":"M 0 0 L 4 0 L 4 4 Z",)";
        return cat::ParseSkin(std::string(start).append(fields).append("}]}"), error);
    };
    const struct {
        std::string_view fields;
        std::wstring_view error;
    } invalid[]{
        {R"("part":"ear","space":"ear")", L"accessories[0].part: accessories go on head, body or tail"},
        {R"("part":"head","space":"head","layer":"middle")", L"accessories[0].layer: expected front or back"},
        {R"("part":"body","space":"body","dome":{})", L"accessories[0].dome: only for head accessories in head space"},
        {R"("part":"head","space":"head","dome":{"center":[0,0],"radius":[0,4],"height":2})",
         L"accessories[0].dome: expected"}
    };
    std::wstring error;
    for (const auto& item : invalid) {
        Check(!parse(item.fields, error) && error.compare(0, item.error.size(), item.error) == 0,
              item.fields, failures);
    }
    const auto tail = parse(R"("part":"tail","space":"tail")", error);
    Check(tail && tail->accessories.size() == 1 && tail->accessories.front().at == 20,
          "shorthair tail accessory defaults to segment 20", failures);
    const auto head = parse(R"("part":"head","space":"head","depth":0,"dome":{"center":[-900,700],"radius":[1,600],"height":-2,"base":60})", error);
    Check(head && !head->accessories.front().mark.onHead, "explicit zero depth stays flat", failures);
    if (head && head->accessories.front().mark.dome) {
        const auto& dome = *head->accessories.front().mark.dome;
        Check(dome.center.X == -500 && dome.center.Y == 500 && dome.radius.X == 1 && dome.radius.Y == 500 &&
              dome.height == 0 && dome.base == 30, "dome dimensions and depth are clamped", failures);
    } else {
        Check(false, "dome dimensions parse", failures);
    }
}

void CheckStandaloneItems(int& failures) {
    constexpr std::string_view item = R"({"name":"Glasses","slot":"face","shapes":[]})";
    Check(cat::IsAccessoryItem(item), "standalone accessory is recognized", failures);
    Check(cat::IsAccessoryItem(std::string("\xEF\xBB\xBF").append(item)), "UTF-8 BOM is accepted", failures);
    const std::string atLimit = std::string(item) + std::string(cat::maxSkinBytes - item.size(), ' ');
    Check(cat::IsAccessoryItem(atLimit), "accessory at the byte limit is recognized", failures);
    Check(!cat::IsAccessoryItem(atLimit + ' '), "oversized accessory is rejected", failures);
    for (const auto* invalid : {
             R"({"format":null,"slot":"face","shapes":[]})",
             R"({"palette":null,"slot":"face","shapes":[]})",
             R"({"slot":1,"shapes":[]})",
             R"({"slot":"face","shapes":{}})",
             R"({"slot":"face"})",
             R"({"shapes":[]})",
             R"([{"slot":"face","shapes":[]}])",
             R"({"slot":"face","shapes":[])"}) {
        Check(!cat::IsAccessoryItem(invalid), invalid, failures);
    }
}

} // namespace

int main() {
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    Gdiplus::GdiplusStartupInput startup;
    ULONG_PTR token = 0;
    if (Gdiplus::GdiplusStartup(&token, &startup, nullptr) != Gdiplus::Ok) return 2;
    int failures = 0;
    CheckValidation(failures);
    CheckStandaloneItems(failures);
    for (const auto* name : {"christmas-orange.meltycat", "little-gentleman.meltycat",
                             "marshmallow.meltycat", "accessory-edges.meltycat"}) {
        CheckFixture(name, failures);
    }
    Gdiplus::GdiplusShutdown(token);
    winrt::uninit_apartment();
    return failures != 0;
}
