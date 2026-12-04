#pragma once

#include "encounter_library.h"
#include "tray_menu.h"

#include <functional>

class EncountersWindow {
public:
    EncountersWindow(TrayMenu& menu, const encounters::Runtime& runtime, encounters::Library& library,
                     std::function<void()> changed, std::function<void(std::wstring_view)> cancel,
                     std::function<void(encounters::InstalledEncounter)> tryPlay);
    ~EncountersWindow();

    HWND Handle() const { return window_; }
    void Show(const std::filesystem::path& file = {});
    void Refresh();
    void SetTryAvailable(bool available);
    bool HandleKey(MSG& message) const;

private:
    struct Row {
        encounters::InstalledEncounter entry;
        HWND icon, title, toggle, by, description, trigger, attempt, update, remove, status, signal, guide;
        int top;
    };

    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK ListProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
                                     UINT_PTR, DWORD_PTR context);
    LRESULT OnMessage(UINT message, WPARAM wParam, LPARAM lParam);
    void BuildRows();
    void RefreshFont();
    void Layout();
    void LayoutRows();
    void Scroll(int position);
    void Paint();
    void PaintList(HDC dc) const;
    void RefreshStatus();
    void RefreshCopyLabel();
    void CopyGuide();
    void ChooseFile(std::wstring_view updateId = {});
    void ImportFile(const std::filesystem::path& file, std::wstring_view updateId = {});
    void ImportText(std::string_view text, std::wstring_view updateId = {});
    void Paste();
    void Toggle(const Row& row);
    void Remove(const Row& row);
    void Status(std::wstring_view message);
    void Refused(std::wstring_view reason);

    TrayMenu& menu_;
    const encounters::Runtime& runtime_;
    encounters::Library& library_;
    std::function<void()> changed_;
    std::function<void(std::wstring_view)> cancel_;
    std::function<void(encounters::InstalledEncounter)> tryPlay_;
    HWND window_ = nullptr, returnTo_ = nullptr;
    HWND list_ = nullptr, intro_ = nullptr, hint_ = nullptr, choose_ = nullptr, paste_ = nullptr, status_ = nullptr;
    HFONT font_ = nullptr, titleFont_ = nullptr;
    std::vector<Row> rows_;
    std::filesystem::path pendingDrop_;
    RECT dropBox_{};
    int scroll_ = 0;
    bool dragOver_ = false, ole_ = false, dropRegistered_ = false, tryAvailable_ = false, confirming_ = false;
    ULONGLONG copiedUntil_ = 0;
};
