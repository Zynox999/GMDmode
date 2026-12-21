#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "geode/mod_info.hpp"
#include "geode/mod_manager.hpp"
#include "geode/native_mod_loader.hpp"
#include "geode/version.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace {

constexpr int ID_SEARCH = 1001;
constexpr int ID_LIST = 1002;
constexpr int ID_TOGGLE = 1003;
constexpr int ID_REFRESH = 1004;
constexpr int ID_DETAILS = 1005;

HINSTANCE g_instance = nullptr;
HWND g_search = nullptr;
HWND g_list = nullptr;
HWND g_toggle = nullptr;
HWND g_details = nullptr;
HFONT g_font = nullptr;
HBRUSH g_background = nullptr;
geode::ModManager g_manager{"mods"};
geode::NativeModLoader g_loader;
std::vector<geode::ModInfo> g_visible_mods;
bool g_initial_load_attempted = false;

std::wstring widen(const std::string& value) {
    if (value.empty()) return {};
    const int count = MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, nullptr, 0);
    if (count <= 1) return std::wstring(value.begin(), value.end());
    std::wstring result(static_cast<std::size_t>(count), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, result.data(), count);
    result.pop_back();
    return result;
}

std::wstring get_text(HWND control) {
    const int length = GetWindowTextLengthW(control);
    std::wstring value(static_cast<std::size_t>(length) + 1, L'\0');
    GetWindowTextW(control, value.data(), length + 1);
    value.resize(static_cast<std::size_t>(length));
    return value;
}

void set_details(const geode::ModInfo* mod) {
    if (!mod) {
        SetWindowTextW(g_details, L"Select a mod to view its information.");
        SetWindowTextW(g_toggle, L"Enable / Disable");
        EnableWindow(g_toggle, FALSE);
        return;
    }

    const std::wstring details =
        L"Name: " + widen(mod->name) +
        L"\r\nID: " + widen(mod->id) +
        L"\r\nVersion: " + widen(mod->version) +
        L"\r\nStatus: " + (mod->enabled ? L"Enabled" : L"Disabled") +
        L"\r\n\r\n" + widen(mod->description) +
        L"\r\nRuntime: " + (g_loader.is_loaded(mod->id) ? L"Loaded" : L"Not loaded") +
        L"\r\n\r\n" + widen(mod->description);
    SetWindowTextW(g_details, details.c_str());
    SetWindowTextW(g_toggle, mod->enabled ? L"Disable mod" : L"Enable mod");
    EnableWindow(g_toggle, TRUE);
}

void refresh_list() {
    const std::wstring query = get_text(g_search);
    SendMessageW(g_list, LB_RESETCONTENT, 0, 0);
    g_visible_mods.clear();

    const auto all_mods = g_manager.discover();

    // Load saved enabled modules once at startup. Search keystrokes must not
    // repeatedly execute module initialization code.
    if (!g_initial_load_attempted) {
        g_initial_load_attempted = true;
        for (const auto& mod : all_mods) {
            if (mod.enabled) (void)g_loader.load(mod);
        }
    }

    for (const auto& mod : all_mods) {
        const std::wstring searchable = widen(mod.name + " " + mod.id);
        if (!query.empty() && searchable.find(query) == std::wstring::npos) continue;

        g_visible_mods.push_back(mod);
        const std::wstring label =
            std::wstring(mod.enabled ? L"[ON]  " : L"[OFF] ") +
            widen(mod.name) + L"  (" + widen(mod.id) + L")";
        SendMessageW(g_list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
    }

    if (g_visible_mods.empty()) {
        set_details(nullptr);
    } else {
        SendMessageW(g_list, LB_SETCURSEL, 0, 0);
        set_details(&g_visible_mods.front());
    }
}

void select_current() {
    const LRESULT selected = SendMessageW(g_list, LB_GETCURSEL, 0, 0);
    if (selected == LB_ERR || static_cast<std::size_t>(selected) >= g_visible_mods.size()) {
        set_details(nullptr);
        return;
    }
    set_details(&g_visible_mods[static_cast<std::size_t>(selected)]);
}

void create_controls(HWND window) {
    g_font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                         CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

    auto make_control = [&](DWORD ex_style, const wchar_t* type, const wchar_t* text,
                            DWORD style, int x, int y, int width, int height, int id) {
        HWND control = CreateWindowExW(ex_style, type, text, style,
            x, y, width, height, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
            g_instance, nullptr);
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), TRUE);
        return control;
    };

    make_control(0, L"STATIC", L"GMDmode", WS_CHILD | WS_VISIBLE, 24, 18, 150, 32, 0);
    make_control(0, L"STATIC", L"MOD LIBRARY  /  WINDOWS", WS_CHILD | WS_VISIBLE,
                 25, 48, 260, 22, 0);
    make_control(WS_EX_CLIENTEDGE, L"EDIT", L"",
                 WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 24, 88, 350, 32, ID_SEARCH);
    g_search = GetDlgItem(window, ID_SEARCH);

    make_control(0, L"STATIC", L"INSTALLED MODS", WS_CHILD | WS_VISIBLE,
                 24, 135, 220, 24, 0);
    g_list = make_control(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
        24, 164, 430, 300, ID_LIST);

    make_control(0, L"STATIC", L"MOD DETAILS", WS_CHILD | WS_VISIBLE,
                 480, 135, 220, 24, 0);
    g_details = make_control(WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
        480, 164, 350, 220, ID_DETAILS);

    g_toggle = make_control(0, L"BUTTON", L"Enable / Disable",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 480, 405, 165, 38, ID_TOGGLE);
    make_control(0, L"BUTTON", L"Refresh",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 24, 480, 110, 34, ID_REFRESH);
    make_control(0, L"STATIC", L"Native DLL modules run with the same permissions as GMDmode. Use trusted mods only.",
        WS_CHILD | WS_VISIBLE, 24, 535, 650, 24, 0);
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_CREATE:
        create_controls(window);
        refresh_list();
        return 0;
    case WM_COMMAND:
        if (LOWORD(wparam) == ID_SEARCH && HIWORD(wparam) == EN_CHANGE) {
            refresh_list();
            return 0;
        }
        if (LOWORD(wparam) == ID_LIST && HIWORD(wparam) == LBN_SELCHANGE) {
            select_current();
            return 0;
        }
        if (LOWORD(wparam) == ID_REFRESH) {
            refresh_list();
            return 0;
        }
        if (LOWORD(wparam) == ID_TOGGLE) {
            const LRESULT selected = SendMessageW(g_list, LB_GETCURSEL, 0, 0);
            if (selected != LB_ERR &&
                static_cast<std::size_t>(selected) < g_visible_mods.size()) {
                const auto mod = g_visible_mods[static_cast<std::size_t>(selected)];
                if (!mod.enabled) {
                    if (!g_manager.set_enabled(mod.id, true)) {
                        MessageBoxW(window, L"Could not enable this mod in mod.ini.",
                                    L"GMDmode", MB_OK | MB_ICONWARNING);
                        return 0;
                    }

                    const auto updated_mods = g_manager.discover();
                    const auto found = std::find_if(updated_mods.begin(), updated_mods.end(),
                        [&](const geode::ModInfo& item) { return item.id == mod.id; });
                    if (found == updated_mods.end() || !g_loader.load(*found)) {
                        (void)g_manager.set_enabled(mod.id, false);
                        MessageBoxW(window,
                            L"The mod was not loaded. Check that its DLL exists at "
                            L"mods/<id>/bin/<id>.dll and that it is a compatible trusted module. "
                            L"The mod has been disabled again.",
                            L"GMDmode", MB_OK | MB_ICONWARNING);
                    }
                } else {
                    if (g_loader.is_loaded(mod.id) && !g_loader.unload(mod.id)) {
                        MessageBoxW(window, L"Could not unload the mod. Its enabled state was not changed.",
                                    L"GMDmode", MB_OK | MB_ICONWARNING);
                        return 0;
                    }
                    if (!g_manager.set_enabled(mod.id, false)) {
                        (void)g_loader.load(mod);
                        MessageBoxW(window,
                            L"Could not update mod.ini. The mod was reloaded to keep its runtime state consistent.",
                            L"GMDmode", MB_OK | MB_ICONWARNING);
                    }
                }
                refresh_list();
            }
            return 0;
        }
        break;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        HDC dc = reinterpret_cast<HDC>(wparam);
        SetTextColor(dc, RGB(225, 228, 235));
        SetBkColor(dc, RGB(29, 32, 39));
        return reinterpret_cast<LRESULT>(g_background);
    }
    case WM_DESTROY:
        if (g_font) DeleteObject(g_font);
        g_loader.unload_all();
        if (g_background) DeleteObject(g_background);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show_command) {
    g_instance = instance;
    g_background = CreateSolidBrush(RGB(29, 32, 39));

    const wchar_t class_name[] = L"GeodeManagerWindow";
    WNDCLASSW window_class{};
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = instance;
    window_class.lpszClassName = class_name;
    window_class.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    window_class.hbrBackground = g_background;
    window_class.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    if (!RegisterClassW(&window_class)) return 1;

    HWND window = CreateWindowExW(0, class_name, L"GMDmode — Mod Manager",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 880, 640,
        nullptr, nullptr, instance, nullptr);
    if (!window) return 1;

    ShowWindow(window, show_command);
    UpdateWindow(window);

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}

#endif
