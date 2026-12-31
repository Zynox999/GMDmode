#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <shobjidl.h>

#include "geode/catalog.hpp"
#include "geode/logger.hpp"
#include "geode/mod_info.hpp"
#include "geode/mod_manager.hpp"
#include "geode/native_mod_loader.hpp"
#include "geode/package_installer.hpp"
#include "geode/remote_catalog.hpp"
#include "geode/version.hpp"

#include <algorithm>
#include <atomic>
#include <cwctype>
#include <filesystem>
#include <iterator>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {

constexpr int ID_SEARCH = 1001;
constexpr int ID_LIST = 1002;
constexpr int ID_TOGGLE = 1003;
constexpr int ID_REFRESH = 1004;
constexpr int ID_DETAILS = 1005;
constexpr int ID_LOGS = 1006;
constexpr int ID_LOG_CLEAR = 1007;
constexpr int ID_LOG_VIEW = 1008;
constexpr int ID_INSTALL = 1009;
constexpr int ID_REMOVE = 1010;
constexpr int ID_CATALOG = 1011;
constexpr int ID_CATALOG_SEARCH = 1012;
constexpr int ID_CATALOG_LIST = 1013;
constexpr int ID_CATALOG_DETAILS = 1014;
constexpr int ID_CATALOG_UPDATE = 1015;
constexpr int ID_CATALOG_INSTALL = 1016;
constexpr int ID_CATALOG_CANCEL = 1019;
constexpr int ID_CATALOG_FILTER = 1020;
constexpr int ID_CATALOG_SORT = 1021;
constexpr int ID_CATALOG_PACKAGE_FILTER = 1022;
constexpr int ID_CATALOG_CLEAR_FILTERS = 1023;
constexpr int ID_MAIN_COUNT = 1024;
constexpr int ID_MAIN_FILTER = 1025;
constexpr UINT WM_CATALOG_INSTALL_DONE = WM_APP + 1;
constexpr UINT WM_CATALOG_INSTALL_PROGRESS = WM_APP + 2;

struct CatalogInstallResult { bool success = false; bool cancelled = false; std::wstring error; };

HINSTANCE g_instance = nullptr;
HWND g_main_window = nullptr;
std::thread g_catalog_install_thread;
bool g_catalog_install_running = false;
std::atomic_bool g_catalog_install_cancel{false};
HWND g_search = nullptr;
HWND g_list = nullptr;
HWND g_main_count = nullptr;
HWND g_main_filter = nullptr;
HWND g_toggle = nullptr;
HWND g_details = nullptr;
HWND g_log_window = nullptr;
HWND g_log_view = nullptr;
HWND g_catalog_window = nullptr;
bool g_catalog_restoring_placement = false;
HWND g_catalog_search = nullptr;
HWND g_catalog_filter = nullptr;
HWND g_catalog_package_filter = nullptr;
HWND g_catalog_sort = nullptr;
HWND g_catalog_count = nullptr;
HWND g_catalog_active_filters = nullptr;
HWND g_catalog_list = nullptr;
HWND g_catalog_details = nullptr;
HWND g_catalog_status = nullptr;
HWND g_catalog_progress = nullptr;
HWND g_catalog_cancel = nullptr;
HFONT g_font = nullptr;
HBRUSH g_background = nullptr;
geode::ModManager g_manager{"mods"};
geode::CatalogManager g_catalog{"catalog/index.ini"};
std::vector<geode::CatalogEntry> g_visible_catalog_entries;
std::wstring g_catalog_saved_selection;
geode::NativeModLoader g_loader;
std::vector<geode::ModInfo> g_visible_mods;
std::wstring g_main_saved_selection;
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

    const std::filesystem::path mod_directory =
        std::filesystem::path(mod->directory).lexically_normal();
    const std::filesystem::path dll_path =
        (mod_directory / "bin" / (mod->id + ".dll")).lexically_normal();
    std::error_code dll_error;
    const bool dll_exists = std::filesystem::is_regular_file(dll_path, dll_error) &&
                            !dll_error;
    const std::wstring details =
        L"Name: " + widen(mod->name) +
        L"\r\nID: " + widen(mod->id) +
        L"\r\nVersion: " + widen(mod->version) +
        L"\r\nStatus: " + (mod->enabled ? L"Enabled" : L"Disabled") +
        L"\r\nRuntime: " + (g_loader.is_loaded(mod->id) ? L"Loaded" : L"Not loaded") +
        L"\r\nDLL: " + (dll_exists ? L"Found" : L"Not found") +
        L"\r\nMod folder: " + mod_directory.wstring() +
        L"\r\nExpected DLL: " + dll_path.wstring() +
        L"\r\n\r\n" + widen(mod->description);
    SetWindowTextW(g_details, details.c_str());
    SetWindowTextW(g_toggle, mod->enabled ? L"Disable mod" : L"Enable mod");
    EnableWindow(g_toggle, TRUE);
}

void extend_list_horizontal_scroll(HWND list, const std::wstring& label) {
    if (!list || !IsWindow(list)) return;
    HDC dc = GetDC(list);
    if (!dc) return;
    HGDIOBJ previous_font = nullptr;
    if (g_font) previous_font = SelectObject(dc, g_font);
    SIZE text_size{};
    const BOOL measured = GetTextExtentPoint32W(
        dc, label.c_str(), static_cast<int>(label.size()), &text_size);
    if (previous_font) SelectObject(dc, previous_font);
    ReleaseDC(list, dc);
    if (!measured) return;

    const LRESULT current_extent =
        SendMessageW(list, LB_GETHORIZONTALEXTENT, 0, 0);
    const int required_extent = text_size.cx + 24;
    if (required_extent > current_extent) {
        SendMessageW(list, LB_SETHORIZONTALEXTENT,
                     static_cast<WPARAM>(required_extent), 0);
    }
}

const wchar_t* catalog_preferences_path();

void load_main_filter() {
    const UINT saved = GetPrivateProfileIntW(L"MainWindow", L"StatusFilter", 0,
                                             catalog_preferences_path());
    if (g_main_filter) SendMessageW(g_main_filter, CB_SETCURSEL,
        static_cast<WPARAM>(saved <= 2 ? saved : 0), 0);
}

void save_main_filter() {
    if (!g_main_filter) return;
    const LRESULT selected = SendMessageW(g_main_filter, CB_GETCURSEL, 0, 0);
    const UINT value = selected >= 0 && selected <= 2 ? static_cast<UINT>(selected) : 0;
    WritePrivateProfileStringW(L"MainWindow", L"StatusFilter",
        std::to_wstring(value).c_str(), catalog_preferences_path());
}

void load_main_search() {
    wchar_t search[1024]{};
    GetPrivateProfileStringW(L"MainWindow", L"Search", L"", search,
                             static_cast<DWORD>(std::size(search)),
                             catalog_preferences_path());
    if (g_search) SetWindowTextW(g_search, search);
}

void save_main_search() {
    if (!g_search) return;
    const std::wstring search = get_text(g_search);
    WritePrivateProfileStringW(L"MainWindow", L"Search", search.c_str(),
                               catalog_preferences_path());
}

void load_main_selection() {
    wchar_t selected[512]{};
    GetPrivateProfileStringW(L"MainWindow", L"SelectedModId", L"",
                             selected, static_cast<DWORD>(std::size(selected)),
                             catalog_preferences_path());
    g_main_saved_selection = selected;
}

void save_main_selection(const std::wstring& id) {
    g_main_saved_selection = id;
    std::error_code error;
    std::filesystem::create_directories("catalog", error);
    WritePrivateProfileStringW(L"MainWindow", L"SelectedModId", id.c_str(),
                               catalog_preferences_path());
}

void refresh_list() {
    const std::wstring query = get_text(g_search);
    const LRESULT enabled_filter = g_main_filter
        ? SendMessageW(g_main_filter, CB_GETCURSEL, 0, 0) : 0;
    std::wstring normalized_query = query;
    std::transform(normalized_query.begin(), normalized_query.end(),
        normalized_query.begin(), [](wchar_t character) {
            return static_cast<wchar_t>(towlower(character));
        });
    std::string previously_selected_id;
    const LRESULT old_selection = SendMessageW(g_list, LB_GETCURSEL, 0, 0);
    if (old_selection != LB_ERR &&
        static_cast<std::size_t>(old_selection) < g_visible_mods.size()) {
        previously_selected_id = g_visible_mods[static_cast<std::size_t>(old_selection)].id;
    }

    if (previously_selected_id.empty() && !g_main_saved_selection.empty())
        previously_selected_id.assign(g_main_saved_selection.begin(),
                                       g_main_saved_selection.end());

    SendMessageW(g_list, LB_RESETCONTENT, 0, 0);
    SendMessageW(g_list, LB_SETHORIZONTALEXTENT, 0, 0);
    g_visible_mods.clear();

    auto all_mods = g_manager.discover();
    const auto normalized_name = [](const std::string& name) {
        std::wstring value = widen(name);
        std::transform(value.begin(), value.end(), value.begin(),
            [](wchar_t character) {
                return static_cast<wchar_t>(towlower(character));
            });
        return value;
    };
    std::stable_sort(all_mods.begin(), all_mods.end(),
        [&](const geode::ModInfo& left, const geode::ModInfo& right) {
            const std::wstring left_name = normalized_name(left.name);
            const std::wstring right_name = normalized_name(right.name);
            if (left_name != right_name) return left_name < right_name;
            return left.id < right.id;
        });

    if (g_main_filter && IsWindow(g_main_filter)) {
        const auto enabled_count = static_cast<std::size_t>(std::count_if(
            all_mods.begin(), all_mods.end(),
            [](const geode::ModInfo& mod) { return mod.enabled; }));
        const std::size_t disabled_count = all_mods.size() - enabled_count;
        SendMessageW(g_main_filter, CB_RESETCONTENT, 0, 0);
        const std::wstring all_label = L"All mods (" +
            std::to_wstring(all_mods.size()) + L")";
        const std::wstring enabled_label = L"Enabled (" +
            std::to_wstring(enabled_count) + L")";
        const std::wstring disabled_label = L"Disabled (" +
            std::to_wstring(disabled_count) + L")";
        SendMessageW(g_main_filter, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(all_label.c_str()));
        SendMessageW(g_main_filter, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(enabled_label.c_str()));
        SendMessageW(g_main_filter, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(disabled_label.c_str()));
        const LRESULT safe_filter = enabled_filter >= 0 && enabled_filter <= 2
            ? enabled_filter : 0;
        SendMessageW(g_main_filter, CB_SETCURSEL,
                     static_cast<WPARAM>(safe_filter), 0);
    }

    // Load saved enabled modules once at startup. Search keystrokes must not
    // repeatedly execute module initialization code.
    if (!g_initial_load_attempted) {
        g_initial_load_attempted = true;
        for (const auto& mod : all_mods) {
            if (mod.enabled) (void)g_loader.load(mod);
        }
    }

    LRESULT selection_to_restore = LB_ERR;
    for (const auto& mod : all_mods) {
        std::wstring searchable = widen(mod.name + " " + mod.id);
        std::transform(searchable.begin(), searchable.end(), searchable.begin(),
            [](wchar_t character) {
                return static_cast<wchar_t>(towlower(character));
            });
        if (!normalized_query.empty() &&
            searchable.find(normalized_query) == std::wstring::npos) continue;
        if (enabled_filter == 1 && !mod.enabled) continue;
        if (enabled_filter == 2 && mod.enabled) continue;

        const auto index = g_visible_mods.size();
        g_visible_mods.push_back(mod);
        const std::wstring label =
            std::wstring(mod.enabled ? L"[ON]  " : L"[OFF] ") +
            widen(mod.name) + L"  (" + widen(mod.id) + L")";
        SendMessageW(g_list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        extend_list_horizontal_scroll(g_list, label);
        if (!previously_selected_id.empty() && mod.id == previously_selected_id) {
            selection_to_restore = static_cast<LRESULT>(index);
        }
    }

    if (g_main_count && IsWindow(g_main_count)) {
        const auto enabled_count = static_cast<std::size_t>(std::count_if(
            all_mods.begin(), all_mods.end(),
            [](const geode::ModInfo& mod) { return mod.enabled; }));
        const std::size_t disabled_count = all_mods.size() - enabled_count;
        const std::wstring count_text = L"INSTALLED MODS (" +
            std::to_wstring(g_visible_mods.size()) + L"/" +
            std::to_wstring(all_mods.size()) + L")  ON " +
            std::to_wstring(enabled_count) + L"  OFF " +
            std::to_wstring(disabled_count);
        SetWindowTextW(g_main_count, count_text.c_str());
    }

    if (g_visible_mods.empty()) {
        set_details(nullptr);
        if (g_details && IsWindow(g_details)) {
            const wchar_t* message = all_mods.empty()
                ? L"No mods are installed yet. Use Install from folder or open the catalog."
                : (query.empty() && enabled_filter == 0
                    ? L"No installed mods are available."
                    : L"No installed mods match the current search and status filter. Clear the search with Esc or choose All mods.");
            SetWindowTextW(g_details, message);
        }
    } else {
        if (selection_to_restore == LB_ERR) selection_to_restore = 0;
        SendMessageW(g_list, LB_SETCURSEL, static_cast<WPARAM>(selection_to_restore), 0);
        const auto& selected_mod = g_visible_mods[static_cast<std::size_t>(selection_to_restore)];
        set_details(&selected_mod);
        if (g_main_saved_selection.empty()) save_main_selection(widen(selected_mod.id));
    }
}

void select_current() {
    const LRESULT selected = SendMessageW(g_list, LB_GETCURSEL, 0, 0);
    if (selected == LB_ERR || static_cast<std::size_t>(selected) >= g_visible_mods.size()) {
        set_details(nullptr);
        return;
    }
    const auto& mod = g_visible_mods[static_cast<std::size_t>(selected)];
    save_main_selection(widen(mod.id));
    set_details(&mod);
}


std::wstring choose_mod_folder(HWND owner) {
    IFileDialog* dialog = nullptr;
    const HRESULT create_result = CoCreateInstance(
        CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&dialog));
    if (FAILED(create_result) || !dialog) return {};

    DWORD options = 0;
    HRESULT result = dialog->GetOptions(&options);
    if (SUCCEEDED(result)) {
        result = dialog->SetOptions(options | FOS_PICKFOLDERS |
                                    FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    }
    if (SUCCEEDED(result)) result = dialog->Show(owner);

    std::wstring selected;
    if (SUCCEEDED(result)) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dialog->GetResult(&item)) && item) {
            PWSTR path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                selected = path;
                CoTaskMemFree(path);
            }
            item->Release();
        }
    }
    dialog->Release();
    return selected;
}

std::wstring catalog_install_status(const geode::CatalogEntry& entry) {
    const auto installed = g_manager.discover();
    const auto found = std::find_if(installed.begin(), installed.end(),
        [&](const geode::ModInfo& mod) { return mod.id == entry.id; });
    if (found == installed.end()) return L"Not installed";
    if (found->version == entry.version) return L"Installed (latest catalog version)";
    return L"Update available (installed: " + widen(found->version) + L")";
}

void refresh_catalog_list() {
    if (!g_catalog_list || !IsWindow(g_catalog_list)) return;
    const std::wstring query = get_text(g_catalog_search);
    std::string previously_selected_id;
    const LRESULT old_selection = SendMessageW(g_catalog_list, LB_GETCURSEL, 0, 0);
    if (old_selection != LB_ERR &&
        static_cast<std::size_t>(old_selection) < g_visible_catalog_entries.size()) {
        previously_selected_id =
            g_visible_catalog_entries[static_cast<std::size_t>(old_selection)].id;
    }

    const auto lower = [](std::wstring value) {
        std::transform(value.begin(), value.end(), value.begin(),
            [](wchar_t character) { return static_cast<wchar_t>(towlower(character)); });
        return value;
    };
    if (previously_selected_id.empty() && !g_catalog_saved_selection.empty()) {
        previously_selected_id = std::string(g_catalog_saved_selection.begin(),
                                              g_catalog_saved_selection.end());
    }

    const std::wstring normalized_query = lower(query);
    const auto installed = g_manager.discover();
    const LRESULT status_filter = g_catalog_filter
        ? SendMessageW(g_catalog_filter, CB_GETCURSEL, 0, 0) : 0;
    const LRESULT package_filter = g_catalog_package_filter
        ? SendMessageW(g_catalog_package_filter, CB_GETCURSEL, 0, 0) : 0;
    const LRESULT sort_mode = g_catalog_sort
        ? SendMessageW(g_catalog_sort, CB_GETCURSEL, 0, 0) : 0;

    SendMessageW(g_catalog_list, LB_RESETCONTENT, 0, 0);
    SendMessageW(g_catalog_list, LB_SETHORIZONTALEXTENT, 0, 0);
    g_visible_catalog_entries.clear();
    LRESULT selection_to_restore = LB_ERR;

    auto catalog_entries = g_catalog.load();
    const std::size_t catalog_total = catalog_entries.size();
    const auto status_rank = [&](const geode::CatalogEntry& entry) {
        const auto found = std::find_if(installed.begin(), installed.end(),
            [&](const geode::ModInfo& mod) { return mod.id == entry.id; });
        if (found == installed.end()) return 0; // New
        return found->version == entry.version ? 1 : 2; // Installed / update
    };
    std::stable_sort(catalog_entries.begin(), catalog_entries.end(),
        [&](const geode::CatalogEntry& left, const geode::CatalogEntry& right) {
            if (sort_mode == 1) {
                const int left_rank = status_rank(left);
                const int right_rank = status_rank(right);
                if (left_rank != right_rank) return left_rank < right_rank;
            }
            if (sort_mode == 3 || sort_mode == 4) {
                const std::wstring left_author = lower(widen(left.author));
                const std::wstring right_author = lower(widen(right.author));
                if (left_author != right_author) {
                    return sort_mode == 4 ? left_author > right_author
                                          : left_author < right_author;
                }
            }
            const std::wstring left_name = lower(widen(left.name));
            const std::wstring right_name = lower(widen(right.name));
            if (left_name != right_name) {
                return sort_mode == 2 ? left_name > right_name : left_name < right_name;
            }
            return left.id < right.id;
        });

    for (const auto& entry : catalog_entries) {
        const std::wstring searchable = lower(widen(entry.name + " " + entry.id + " " + entry.author + " " + entry.description));
        if (!normalized_query.empty() &&
            searchable.find(normalized_query) == std::wstring::npos) continue;

        const auto found = std::find_if(installed.begin(), installed.end(),
            [&](const geode::ModInfo& mod) { return mod.id == entry.id; });
        const bool is_installed = found != installed.end();
        const bool has_update = is_installed && found->version != entry.version;
        if (status_filter == 1 && is_installed) continue;
        if (status_filter == 2 && !is_installed) continue;
        if (status_filter == 3 && !has_update) continue;
        const bool has_verified_package =
            !entry.package_url.empty() && !entry.sha256.empty();
        if (package_filter == 1 && !has_verified_package) continue;
        if (package_filter == 2 && has_verified_package) continue;

        const auto index = g_visible_catalog_entries.size();
        g_visible_catalog_entries.push_back(entry);
        const std::wstring state = found == installed.end() ? L"[NEW] " :
            (found->version == entry.version ? L"[INSTALLED] " : L"[UPDATE] ");
        const std::wstring label = state + widen(entry.name) + L"  (" +
            widen(entry.id) + L")  v" + widen(entry.version);
        SendMessageW(g_catalog_list, LB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(label.c_str()));
        extend_list_horizontal_scroll(g_catalog_list, label);
        if (!previously_selected_id.empty() && entry.id == previously_selected_id) {
            selection_to_restore = static_cast<LRESULT>(index);
        }
    }

    if (g_catalog_count && IsWindow(g_catalog_count)) {
        const std::wstring count_text = L"Showing " +
            std::to_wstring(g_visible_catalog_entries.size()) + L" of " +
            std::to_wstring(catalog_total) + L" mods";
        SetWindowTextW(g_catalog_count, count_text.c_str());
    }

    if (g_catalog_active_filters && IsWindow(g_catalog_active_filters)) {
        std::wstring active = L"Active: ";
        bool has_active_filter = false;
        const auto append_filter = [&](const std::wstring& value) {
            if (has_active_filter) active += L" | ";
            active += value;
            has_active_filter = true;
        };
        if (!query.empty()) {
            std::wstring short_query = query;
            if (short_query.size() > 28) short_query = short_query.substr(0, 25) + L"...";
            append_filter(L"Search: " + short_query);
        }
        if (status_filter == 1) append_filter(L"Status: New");
        else if (status_filter == 2) append_filter(L"Status: Installed");
        else if (status_filter == 3) append_filter(L"Status: Updates");
        if (package_filter == 1) append_filter(L"Package: Verified");
        else if (package_filter == 2) append_filter(L"Package: Not verified");
        if (!has_active_filter) active += L"none";
        SetWindowTextW(g_catalog_active_filters, active.c_str());
    }

    if (g_visible_catalog_entries.empty()) {
        std::wstring empty_message;
        if (catalog_total == 0) {
            empty_message = L"The catalog is empty. Check catalog/index.ini or refresh the online catalog.";
        } else if (!normalized_query.empty() || status_filter != 0 || package_filter != 0) {
            empty_message = L"No mods match the current search and filters. Clear the search or choose All mods.";
        } else {
            empty_message = L"No catalog entries are available. Refresh the online catalog and try again.";
        }
        SetWindowTextW(g_catalog_details, empty_message.c_str());
        return;
    }

    if (selection_to_restore == LB_ERR) selection_to_restore = 0;
    SendMessageW(g_catalog_list, LB_SETCURSEL,
                 static_cast<WPARAM>(selection_to_restore), 0);
    const auto& entry =
        g_visible_catalog_entries[static_cast<std::size_t>(selection_to_restore)];
    const auto found = std::find_if(installed.begin(), installed.end(),
        [&](const geode::ModInfo& mod) { return mod.id == entry.id; });
    const std::wstring status = found == installed.end() ? L"Not installed" :
        (found->version == entry.version ? L"Installed (latest catalog version)" :
         L"Update available (installed: " + widen(found->version) + L")");
    const std::wstring details = L"Name: " + widen(entry.name) +
        L"\r\nID: " + widen(entry.id) +
        L"\r\nVersion: " + widen(entry.version) +
        L"\r\nAuthor: " + widen(entry.author) +
        L"\r\nStatus: " + status +
        L"\r\nSHA-256: " + (entry.sha256.empty() ? L"Not provided" : widen(entry.sha256)) +
        L"\r\n\r\n" + widen(entry.description) +
        L"\r\n\r\n" + (entry.package_url.empty() || entry.sha256.empty()
            ? L"No verified package is available."
            : L"Verified package available. Use Install selected to download and install.");
    SetWindowTextW(g_catalog_details, details.c_str());
}

void save_catalog_preferences();

void select_catalog_entry() {
    const LRESULT selected = SendMessageW(g_catalog_list, LB_GETCURSEL, 0, 0);
    if (selected == LB_ERR ||
        static_cast<std::size_t>(selected) >= g_visible_catalog_entries.size()) return;
    const auto& entry = g_visible_catalog_entries[static_cast<std::size_t>(selected)];
    g_catalog_saved_selection = widen(entry.id);
    save_catalog_preferences();
    const std::wstring details = L"Name: " + widen(entry.name) +
        L"\r\nID: " + widen(entry.id) +
        L"\r\nVersion: " + widen(entry.version) +
        L"\r\nAuthor: " + widen(entry.author) +
        L"\r\nStatus: " + catalog_install_status(entry) +
        L"\r\nSHA-256: " + (entry.sha256.empty() ? L"Not provided" : widen(entry.sha256)) +
        L"\r\n\r\n" + widen(entry.description) +
        L"\r\n\r\n" + (entry.package_url.empty() || entry.sha256.empty()
                ? L"No verified package is available."
                : L"Verified package available. Use Install selected to download and install.");
    SetWindowTextW(g_catalog_details, details.c_str());
}

const wchar_t* catalog_preferences_path() {
    return L"catalog/preferences.ini";
}

void load_catalog_preferences() {
    std::error_code error;
    std::filesystem::create_directories("catalog", error);
    wchar_t search[1024]{};
    GetPrivateProfileStringW(L"Catalog", L"Search", L"", search,
                             static_cast<DWORD>(std::size(search)),
                             catalog_preferences_path());
    const int status = GetPrivateProfileIntW(L"Catalog", L"StatusFilter", 0,
                                             catalog_preferences_path());
    const int package = GetPrivateProfileIntW(L"Catalog", L"PackageFilter", 0,
                                              catalog_preferences_path());
    const int sort = GetPrivateProfileIntW(L"Catalog", L"SortMode", 0,
                                           catalog_preferences_path());
    wchar_t selected_id[512]{};
    GetPrivateProfileStringW(L"Catalog", L"SelectedModId", L"", selected_id,
                             static_cast<DWORD>(std::size(selected_id)),
                             catalog_preferences_path());
    g_catalog_saved_selection = selected_id;
    SendMessageW(g_catalog_filter, CB_SETCURSEL, status >= 0 && status <= 3 ? status : 0, 0);
    SendMessageW(g_catalog_package_filter, CB_SETCURSEL,
                 package >= 0 && package <= 2 ? package : 0, 0);
    SendMessageW(g_catalog_sort, CB_SETCURSEL, sort >= 0 && sort <= 4 ? sort : 0, 0);
    SetWindowTextW(g_catalog_search, search);
}
void save_catalog_preferences() {
    if (!g_catalog_search || !g_catalog_filter ||
        !g_catalog_package_filter || !g_catalog_sort) return;
    std::error_code error;
    std::filesystem::create_directories("catalog", error);
    const std::wstring search = get_text(g_catalog_search);
    WritePrivateProfileStringW(L"Catalog", L"Search", search.c_str(),
                               catalog_preferences_path());
    const auto write_number = [](const wchar_t* key, HWND control) {
        const LRESULT value = SendMessageW(control, CB_GETCURSEL, 0, 0);
        const std::wstring text = std::to_wstring(value == CB_ERR ? 0 : value);
        WritePrivateProfileStringW(L"Catalog", key, text.c_str(),
                                   catalog_preferences_path());
    };
    write_number(L"StatusFilter", g_catalog_filter);
    write_number(L"PackageFilter", g_catalog_package_filter);
    write_number(L"SortMode", g_catalog_sort);
    WritePrivateProfileStringW(L"Catalog", L"SelectedModId",
                               g_catalog_saved_selection.c_str(),
                               catalog_preferences_path());
}

void save_catalog_window_placement(HWND window) {
    if (!window || !IsWindow(window) || g_catalog_restoring_placement) return;
    RECT rectangle{};
    if (!GetWindowRect(window, &rectangle)) return;
    const int width = rectangle.right - rectangle.left;
    const int height = rectangle.bottom - rectangle.top;
    if (width < 400 || height < 300 || width > 10000 || height > 10000) return;

    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    const HMONITOR handle = MonitorFromRect(&rectangle, MONITOR_DEFAULTTONULL);
    if (!handle || !GetMonitorInfoW(handle, &monitor)) return;
    const RECT& work = monitor.rcWork;
    if (rectangle.left < work.left || rectangle.top < work.top ||
        rectangle.right > work.right || rectangle.bottom > work.bottom) return;

    std::error_code error;
    std::filesystem::create_directories("catalog", error);
    const auto write_number = [](const wchar_t* key, int value) {
        const std::wstring text = std::to_wstring(value);
        WritePrivateProfileStringW(L"CatalogWindow", key, text.c_str(),
                                   catalog_preferences_path());
    };
    write_number(L"Left", rectangle.left);
    write_number(L"Top", rectangle.top);
    write_number(L"Width", width);
    write_number(L"Height", height);
}

void restore_catalog_window_placement(HWND window) {
    constexpr int missing = -99999;
    const int left = GetPrivateProfileIntW(L"CatalogWindow", L"Left", missing,
                                           catalog_preferences_path());
    const int top = GetPrivateProfileIntW(L"CatalogWindow", L"Top", missing,
                                          catalog_preferences_path());
    const int width = GetPrivateProfileIntW(L"CatalogWindow", L"Width", missing,
                                            catalog_preferences_path());
    const int height = GetPrivateProfileIntW(L"CatalogWindow", L"Height", missing,
                                             catalog_preferences_path());
    if (left == missing || top == missing || width < 400 || height < 300 ||
        width > 10000 || height > 10000) return;

    RECT rectangle{left, top, left + width, top + height};
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    const HMONITOR handle = MonitorFromRect(&rectangle, MONITOR_DEFAULTTONULL);
    if (!handle || !GetMonitorInfoW(handle, &monitor)) return;
    const RECT& work = monitor.rcWork;
    if (rectangle.left < work.left || rectangle.top < work.top ||
        rectangle.right > work.right || rectangle.bottom > work.bottom) return;

    g_catalog_restoring_placement = true;
    SetWindowPos(window, nullptr, left, top, width, height,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    g_catalog_restoring_placement = false;
}

void layout_catalog_window(HWND window) {
    if (!g_catalog_list || !g_catalog_details || !g_catalog_progress) return;
    RECT client{};
    if (!GetClientRect(window, &client)) return;
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    constexpr int margin = 16;
    constexpr int gap = 18;
    constexpr int content_top = 122;
    constexpr int bottom_area = 142;
    const int content_bottom = (std::max)(content_top + 120, height - bottom_area);
    const int content_height = content_bottom - content_top;
    const int available_width = (std::max)(560, width - margin * 2 - gap);
    const int left_width = available_width / 2;
    const int right_x = margin + left_width + gap;
    const int right_width = (std::max)(240, width - right_x - margin);
    const int search_width = (std::max)(200, width - margin * 2 - 150 - 15 - 165);
    if (g_catalog_search)
        SetWindowPos(g_catalog_search, nullptr, margin, 44, search_width, 30,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    HWND update_button = GetDlgItem(window, ID_CATALOG_UPDATE);
    HWND install_button = GetDlgItem(window, ID_CATALOG_INSTALL);
    if (update_button)
        SetWindowPos(update_button, nullptr, width - margin - 165 - 15 - 150,
                     44, 150, 30, SWP_NOZORDER | SWP_NOACTIVATE);
    if (install_button)
        SetWindowPos(install_button, nullptr, width - margin - 165, 44,
                     165, 30, SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(g_catalog_list, nullptr, margin, content_top, left_width,
                 content_height, SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(g_catalog_details, nullptr, right_x, content_top, right_width,
                 content_height, SWP_NOZORDER | SWP_NOACTIVATE);
    if (g_catalog_count)
        SetWindowPos(g_catalog_count, nullptr, width - 210, height - 122, 194, 24,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    if (g_catalog_status)
        SetWindowPos(g_catalog_status, nullptr, margin, height - 94,
                     (std::max)(250, right_x - margin - gap), 24,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    if (g_catalog_active_filters)
        SetWindowPos(g_catalog_active_filters, nullptr, right_x, height - 94,
                     right_width, 24, SWP_NOZORDER | SWP_NOACTIVATE);
    if (g_catalog_progress)
        SetWindowPos(g_catalog_progress, nullptr, margin, height - 68,
                     (std::max)(300, width - margin * 2), 16,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    if (g_catalog_cancel)
        SetWindowPos(g_catalog_cancel, nullptr, width - 150, height - 44, 114, 30,
                     SWP_NOZORDER | SWP_NOACTIVATE);
}

LRESULT CALLBACK catalog_window_proc(HWND window, UINT message,
                                     WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_CREATE: {
        auto make = [&](const wchar_t* type, const wchar_t* text, DWORD style,
                        int x, int y, int width, int height, int id) {
            HWND control = CreateWindowExW(
                0, type, text, WS_CHILD | WS_VISIBLE | style,
                x, y, width, height, window,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                g_instance, nullptr);
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), TRUE);
            return control;
        };
        make(L"STATIC", L"MOD CATALOG  /  LOCAL INDEX", 0, 16, 14, 300, 24, 0);
        g_catalog_search = make(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL,
                                16, 44, 390, 30, ID_CATALOG_SEARCH);
        make(L"STATIC", L"Show:", 0, 16, 88, 48, 24, 0);
        g_catalog_filter = make(L"COMBOBOX", L"", WS_BORDER | CBS_DROPDOWNLIST | WS_VSCROLL,
                                68, 82, 150, 120, ID_CATALOG_FILTER);
        SendMessageW(g_catalog_filter, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"All statuses"));
        SendMessageW(g_catalog_filter, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"New"));
        SendMessageW(g_catalog_filter, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Installed"));
        SendMessageW(g_catalog_filter, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Updates"));
        SendMessageW(g_catalog_filter, CB_SETCURSEL, 0, 0);
        make(L"STATIC", L"Package:", 0, 230, 88, 62, 24, 0);
        g_catalog_package_filter = make(L"COMBOBOX", L"", WS_BORDER | CBS_DROPDOWNLIST | WS_VSCROLL,
                                        294, 82, 180, 120, ID_CATALOG_PACKAGE_FILTER);
        SendMessageW(g_catalog_package_filter, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Any package"));
        SendMessageW(g_catalog_package_filter, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Verified"));
        SendMessageW(g_catalog_package_filter, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Not verified"));
        SendMessageW(g_catalog_package_filter, CB_SETCURSEL, 0, 0);
        make(L"STATIC", L"Sort:", 0, 486, 88, 42, 24, 0);
        g_catalog_sort = make(L"COMBOBOX", L"", WS_BORDER | CBS_DROPDOWNLIST | WS_VSCROLL,
                              530, 82, 220, 120, ID_CATALOG_SORT);
        SendMessageW(g_catalog_sort, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Name (A-Z)"));
        SendMessageW(g_catalog_sort, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Status"));
        SendMessageW(g_catalog_sort, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Name (Z-A)"));
        SendMessageW(g_catalog_sort, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Author (A-Z)"));
        SendMessageW(g_catalog_sort, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Author (Z-A)"));
        SendMessageW(g_catalog_sort, CB_SETCURSEL, 0, 0);
        load_catalog_preferences();
        g_catalog_count = make(L"STATIC", L"Showing 0 of 0 mods", 0,
                               570, 438, 194, 24, 0);
        make(L"BUTTON", L"Update online", BS_PUSHBUTTON,
             420, 44, 150, 30, ID_CATALOG_UPDATE);
        make(L"BUTTON", L"Install selected", BS_PUSHBUTTON,
             585, 44, 165, 30, ID_CATALOG_INSTALL);
        g_catalog_list = make(L"LISTBOX", L"",
            WS_BORDER | WS_VSCROLL | WS_HSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
            16, 122, 390, 296, ID_CATALOG_LIST);
        g_catalog_details = make(L"EDIT", L"",
            WS_BORDER | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
            424, 122, 340, 296, ID_CATALOG_DETAILS);
        make(L"STATIC", L"Packages require a verified URL and SHA-256 before installation.", 0, 16, 438, 390, 24, 0);
        make(L"BUTTON", L"Clear filters", BS_PUSHBUTTON,
             420, 432, 130, 30, ID_CATALOG_CLEAR_FILTERS);
        g_catalog_status = make(L"STATIC", L"Ready", 0, 16, 466, 390, 24, 1017);
        g_catalog_active_filters = make(L"STATIC", L"Active: none", 0,
                                        420, 466, 344, 24, 0);
        g_catalog_progress = make(PROGRESS_CLASSW, L"", PBS_SMOOTH | PBS_MARQUEE,
                                  16, 492, 748, 16, 1018);
        SendMessageW(g_catalog_progress, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
        SendMessageW(g_catalog_progress, PBM_SETPOS, 0, 0);
        g_catalog_cancel = make(L"BUTTON", L"Cancel install", BS_PUSHBUTTON,
                                650, 516, 114, 30, ID_CATALOG_CANCEL);
        EnableWindow(g_catalog_cancel, FALSE);
        refresh_catalog_list();
        restore_catalog_window_placement(window);
        return 0;
    }
    case WM_GETMINMAXINFO: {
        auto* limits = reinterpret_cast<MINMAXINFO*>(lparam);
        limits->ptMinTrackSize.x = 800;
        limits->ptMinTrackSize.y = 600;
        return 0;
    }
    case WM_MOVE:
        if (IsWindowVisible(window) && !g_catalog_restoring_placement)
            save_catalog_window_placement(window);
        return 0;
    case WM_SIZE:
        layout_catalog_window(window);
        if (IsWindowVisible(window) && !g_catalog_restoring_placement)
            save_catalog_window_placement(window);
        return 0;
    case WM_COMMAND:
        if (LOWORD(wparam) == ID_CATALOG_CANCEL && g_catalog_install_running) {
            g_catalog_install_cancel.store(true, std::memory_order_relaxed);
            if (g_catalog_status) SetWindowTextW(g_catalog_status, L"Cancelling download...");
            if (g_catalog_cancel) EnableWindow(g_catalog_cancel, FALSE);
            return 0;
        }
        if (LOWORD(wparam) == ID_CATALOG_CLEAR_FILTERS && HIWORD(wparam) == BN_CLICKED) {
            SetWindowTextW(g_catalog_search, L"");
            SendMessageW(g_catalog_filter, CB_SETCURSEL, 0, 0);
            SendMessageW(g_catalog_package_filter, CB_SETCURSEL, 0, 0);
            save_catalog_preferences();
            refresh_catalog_list();
            return 0;
        }
        if (LOWORD(wparam) == ID_CATALOG_SEARCH && HIWORD(wparam) == EN_CHANGE) {
            save_catalog_preferences();
            refresh_catalog_list();
            return 0;
        }
        if ((LOWORD(wparam) == ID_CATALOG_FILTER ||
             LOWORD(wparam) == ID_CATALOG_PACKAGE_FILTER ||
             LOWORD(wparam) == ID_CATALOG_SORT) && HIWORD(wparam) == CBN_SELCHANGE) {
            save_catalog_preferences();
            refresh_catalog_list();
            return 0;
        }
        if (LOWORD(wparam) == ID_CATALOG_LIST && HIWORD(wparam) == LBN_SELCHANGE) {
            select_catalog_entry();
            return 0;
        }
        if (LOWORD(wparam) == ID_CATALOG_UPDATE) {
            if (geode::refresh_remote_catalog("catalog/index.ini")) {
                refresh_catalog_list();
                MessageBoxW(window, L"Online catalog metadata updated.",
                            L"GMDmode", MB_OK | MB_ICONINFORMATION);
            } else {
                MessageBoxW(window, L"Could not update the online catalog. The previous catalog was kept.",
                            L"GMDmode", MB_OK | MB_ICONWARNING);
            }
            return 0;
        }
        if (LOWORD(wparam) == ID_CATALOG_INSTALL) {
            const LRESULT selected = SendMessageW(g_catalog_list, LB_GETCURSEL, 0, 0);
            if (selected == LB_ERR ||
                static_cast<std::size_t>(selected) >= g_visible_catalog_entries.size()) {
                MessageBoxW(window, L"Select a catalog mod first.", L"GMDmode",
                            MB_OK | MB_ICONINFORMATION);
                return 0;
            }
            const auto entry = g_visible_catalog_entries[static_cast<std::size_t>(selected)];
            if (entry.package_url.empty() || entry.sha256.size() != 64) {
                MessageBoxW(window,
                    L"This entry has no verified package URL and SHA-256. It cannot be installed.",
                    L"GMDmode", MB_OK | MB_ICONWARNING);
                return 0;
            }
            const auto installed = g_manager.discover();
            const auto existing = std::find_if(installed.begin(), installed.end(),
                [&](const geode::ModInfo& mod) { return mod.id == entry.id; });
            if (existing != installed.end()) {
                MessageBoxW(window,
                    L"A mod with this ID is already installed. Remove it before installing another version.",
                    L"GMDmode", MB_OK | MB_ICONWARNING);
                return 0;
            }
            std::error_code fs_error;
            const auto temp_root = std::filesystem::temp_directory_path(fs_error);
            if (fs_error) {
                MessageBoxW(window, L"Could not locate the temporary directory.",
                            L"GMDmode", MB_OK | MB_ICONWARNING);
                return 0;
            }
            const auto staging_parent = temp_root / "GMDmode-package-staging";
            std::filesystem::create_directories(staging_parent, fs_error);
            if (fs_error) {
                MessageBoxW(window, L"Could not create a temporary staging directory.",
                            L"GMDmode", MB_OK | MB_ICONWARNING);
                return 0;
            }
            if (g_catalog_install_running) return 0;
            g_catalog_install_running = true;
            g_catalog_install_cancel.store(false, std::memory_order_relaxed);
            EnableWindow(g_catalog_search, FALSE);
            EnableWindow(g_catalog_filter, FALSE);
            EnableWindow(g_catalog_package_filter, FALSE);
            EnableWindow(g_catalog_sort, FALSE);
            EnableWindow(GetDlgItem(window, ID_CATALOG_CLEAR_FILTERS), FALSE);
            EnableWindow(g_catalog_list, FALSE);
            EnableWindow(g_catalog_details, FALSE);
            EnableWindow(GetDlgItem(window, ID_CATALOG_UPDATE), FALSE);
            EnableWindow(GetDlgItem(window, ID_CATALOG_INSTALL), FALSE);
            EnableWindow(g_catalog_cancel, TRUE);
            SetWindowTextW(g_catalog_cancel, L"Cancel install");
            if (g_main_window) EnableWindow(g_main_window, FALSE);
            SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32514)));
            try {
                g_catalog_install_thread = std::thread([entry, staging_parent, window]() {
                    auto* result = new CatalogInstallResult;
                    try {
                        std::string error;
                        result->success = geode::install_catalog_package(
                            entry, g_manager, staging_parent, error,
                            [window](const std::string& phase) {
                                auto* status = new std::wstring(widen(phase));
                                if (!PostMessageW(window, WM_CATALOG_INSTALL_PROGRESS, 0,
                                                  reinterpret_cast<LPARAM>(status))) delete status;
                            }, &g_catalog_install_cancel);
                        result->cancelled = !result->success && g_catalog_install_cancel.load(std::memory_order_relaxed);
                        result->error = widen(error);
                    } catch (...) {
                        result->success = false;
                        result->error = L"Unexpected error during package installation.";
                    }
                    if (!PostMessageW(window, WM_CATALOG_INSTALL_DONE, 0,
                                      reinterpret_cast<LPARAM>(result))) delete result;
                });
            } catch (...) {
                g_catalog_install_running = false;
                EnableWindow(g_catalog_search, TRUE);
                EnableWindow(g_catalog_filter, TRUE);
                EnableWindow(g_catalog_package_filter, TRUE);
                EnableWindow(g_catalog_sort, TRUE);
                EnableWindow(GetDlgItem(window, ID_CATALOG_CLEAR_FILTERS), TRUE);
                EnableWindow(g_catalog_list, TRUE);
                EnableWindow(g_catalog_details, TRUE);
                EnableWindow(GetDlgItem(window, ID_CATALOG_UPDATE), TRUE);
                EnableWindow(GetDlgItem(window, ID_CATALOG_INSTALL), TRUE);
                EnableWindow(g_catalog_cancel, FALSE);
                if (g_main_window) EnableWindow(g_main_window, TRUE);
                SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)));
                MessageBoxW(window, L"Could not start the background installer.",
                            L"GMDmode", MB_OK | MB_ICONWARNING);
            }
            return 0;
        }
        return 0;
    case WM_CATALOG_INSTALL_PROGRESS: {
        std::unique_ptr<std::wstring> status(reinterpret_cast<std::wstring*>(lparam));
        if (status && g_catalog_status && IsWindow(g_catalog_status)) {
            SetWindowTextW(g_catalog_status, status->c_str());
            if (g_catalog_progress && IsWindow(g_catalog_progress)) {
                const std::wstring prefix = L"Downloading package: ";
                const auto start = status->find(prefix);
                const auto percent = start == std::wstring::npos
                    ? std::wstring::npos : status->find(L'%', start + prefix.size());
                if (percent != std::wstring::npos) {
                    const auto digits = status->substr(start + prefix.size(),
                                                       percent - (start + prefix.size()));
                    try {
                        const int value = std::clamp(std::stoi(digits), 0, 100);
                        SendMessageW(g_catalog_progress, PBM_SETMARQUEE, FALSE, 0);
                        SendMessageW(g_catalog_progress, PBM_SETPOS, value, 0);
                    } catch (...) {
                        SendMessageW(g_catalog_progress, PBM_SETMARQUEE, TRUE, 30);
                    }
                } else if (start != std::wstring::npos) {
                    SendMessageW(g_catalog_progress, PBM_SETMARQUEE, TRUE, 30);
                } else {
                    SendMessageW(g_catalog_progress, PBM_SETMARQUEE, FALSE, 0);
                    SendMessageW(g_catalog_progress, PBM_SETPOS, 0, 0);
                }
            }
        }
        return 0;
    }
    case WM_CATALOG_INSTALL_DONE: {
        std::unique_ptr<CatalogInstallResult> result(
            reinterpret_cast<CatalogInstallResult*>(lparam));
        if (g_catalog_install_thread.joinable()) g_catalog_install_thread.join();
        g_catalog_install_running = false;
        SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)));
        if (g_main_window) EnableWindow(g_main_window, TRUE);
        EnableWindow(g_catalog_search, TRUE);
        EnableWindow(g_catalog_filter, TRUE);
        EnableWindow(g_catalog_package_filter, TRUE);
        EnableWindow(g_catalog_sort, TRUE);
        EnableWindow(GetDlgItem(window, ID_CATALOG_CLEAR_FILTERS), TRUE);
        EnableWindow(g_catalog_list, TRUE);
        EnableWindow(g_catalog_details, TRUE);
        EnableWindow(GetDlgItem(window, ID_CATALOG_UPDATE), TRUE);
        EnableWindow(GetDlgItem(window, ID_CATALOG_INSTALL), TRUE);
        EnableWindow(g_catalog_cancel, FALSE);
        if (g_catalog_status && IsWindow(g_catalog_status))
            SetWindowTextW(g_catalog_status, L"Ready");
        if (g_catalog_progress && IsWindow(g_catalog_progress)) {
            SendMessageW(g_catalog_progress, PBM_SETMARQUEE, FALSE, 0);
            SendMessageW(g_catalog_progress, PBM_SETPOS, result && result->success ? 100 : 0, 0);
        }
        if (result && result->cancelled) {
            if (g_catalog_status) SetWindowTextW(g_catalog_status, L"Installation cancelled");
            if (g_catalog_progress) SendMessageW(g_catalog_progress, PBM_SETPOS, 0, 0);
        } else if (result && result->success) {
            refresh_catalog_list();
            refresh_list();
            MessageBoxW(window,
                L"Mod installed successfully. It remains disabled until you enable it.",
                L"GMDmode", MB_OK | MB_ICONINFORMATION);
        } else {
            const std::wstring message = L"Package installation failed:\r\n" +
                (result ? result->error : L"Installer returned no result.");
            MessageBoxW(window, message.c_str(), L"GMDmode",
                        MB_OK | MB_ICONWARNING);
        }
        return 0;
    }
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORSTATIC: {
        HDC dc = reinterpret_cast<HDC>(wparam);
        SetTextColor(dc, RGB(225, 228, 235));
        SetBkColor(dc, RGB(29, 32, 39));
        return reinterpret_cast<LRESULT>(g_background);
    }
    case WM_CLOSE:
        save_catalog_preferences();
        save_catalog_window_placement(window);
        if (g_catalog_install_running) {
            MessageBoxW(window, L"Please wait for the current installation to finish.",
                        L"GMDmode", MB_OK | MB_ICONINFORMATION);
            return 0;
        }
        ShowWindow(window, SW_HIDE);
        return 0;
    case WM_DESTROY:
        g_catalog_window = nullptr;
        g_catalog_search = nullptr;
        g_catalog_filter = nullptr;
        g_catalog_package_filter = nullptr;
        g_catalog_sort = nullptr;
        g_catalog_count = nullptr;
        g_catalog_active_filters = nullptr;
        g_catalog_list = nullptr;
        g_catalog_details = nullptr;
        g_catalog_status = nullptr;
        g_catalog_cancel = nullptr;
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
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

    g_main_count = make_control(0, L"STATIC", L"INSTALLED MODS (0/0)",
                 WS_CHILD | WS_VISIBLE, 24, 135, 260, 24, ID_MAIN_COUNT);
    g_main_filter = make_control(0, L"COMBOBOX", L"",
                 WS_CHILD | WS_VISIBLE | WS_BORDER | CBS_DROPDOWNLIST | WS_VSCROLL,
                 290, 130, 150, 120, ID_MAIN_FILTER);
    SendMessageW(g_main_filter, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"All mods"));
    SendMessageW(g_main_filter, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Enabled"));
    SendMessageW(g_main_filter, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Disabled"));
    SendMessageW(g_main_filter, CB_SETCURSEL, 0, 0);
    g_list = make_control(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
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
    make_control(0, L"BUTTON", L"Logs",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 150, 480, 110, 34, ID_LOGS);
    make_control(0, L"BUTTON", L"Catalog",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 275, 480, 110, 34, ID_CATALOG);
    make_control(0, L"BUTTON", L"Install from folder",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 480, 455, 165, 34, ID_INSTALL);
    make_control(0, L"BUTTON", L"Remove mod",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 660, 455, 165, 34, ID_REMOVE);
    make_control(0, L"STATIC", L"Native DLL modules run with the same permissions as GMDmode. Use trusted mods only.",
        WS_CHILD | WS_VISIBLE, 24, 535, 650, 24, 0);
}


void refresh_log_view() {
    if (!g_log_view || !IsWindow(g_log_view)) return;
    const auto lines = geode::Logger::entries();
    std::wstring text;
    for (const auto& line : lines) {
        text += widen(line);
        text += L"\r\n";
    }
    SetWindowTextW(g_log_view, text.c_str());
    SendMessageW(g_log_view, EM_SETSEL, static_cast<WPARAM>(-1), static_cast<LPARAM>(-1));
    SendMessageW(g_log_view, EM_SCROLLCARET, 0, 0);
}

LRESULT CALLBACK logs_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_CREATE:
        g_log_view = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY |
            ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL | WS_HSCROLL,
            12, 12, 710, 370, window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_LOG_VIEW)),
            g_instance, nullptr);
        SendMessageW(g_log_view, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), TRUE);
        {
            HWND clear_button = CreateWindowExW(0, L"BUTTON", L"Clear log",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                12, 392, 110, 32, window,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_LOG_CLEAR)),
                g_instance, nullptr);
            SendMessageW(clear_button, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), TRUE);
        }
        refresh_log_view();
        return 0;
    case WM_SIZE:
        if (g_log_view) {
            const int width = LOWORD(lparam);
            const int height = HIWORD(lparam);
            MoveWindow(g_log_view, 12, 12, width - 24, height - 64, TRUE);
            HWND clear_button = GetDlgItem(window, ID_LOG_CLEAR);
            if (clear_button) MoveWindow(clear_button, 12, height - 44, 110, 32, TRUE);
        }
        return 0;
    case WM_COMMAND:
        if (LOWORD(wparam) == ID_LOG_CLEAR) {
            if (!geode::Logger::clear()) {
                MessageBoxW(window, L"Could not clear the log file.", L"GMDmode",
                            MB_OK | MB_ICONWARNING);
            }
            refresh_log_view();
            return 0;
        }
        return 0;
    case WM_CTLCOLOREDIT: {
        HDC dc = reinterpret_cast<HDC>(wparam);
        SetTextColor(dc, RGB(225, 228, 235));
        SetBkColor(dc, RGB(29, 32, 39));
        return reinterpret_cast<LRESULT>(g_background);
    }
    case WM_CLOSE:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        g_log_window = nullptr;
        g_log_view = nullptr;
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}



bool g_main_restoring_placement = false;

void save_main_window_placement(HWND window) {
    if (!window || !IsWindow(window) || g_main_restoring_placement ||
        IsIconic(window) || IsZoomed(window)) return;
    RECT rectangle{};
    if (!GetWindowRect(window, &rectangle)) return;
    const int width = rectangle.right - rectangle.left;
    const int height = rectangle.bottom - rectangle.top;
    if (width < 760 || height < 560 || width > 10000 || height > 10000) return;
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    const HMONITOR handle = MonitorFromRect(&rectangle, MONITOR_DEFAULTTONULL);
    if (!handle || !GetMonitorInfoW(handle, &monitor)) return;
    const RECT& work = monitor.rcWork;
    if (rectangle.left < work.left || rectangle.top < work.top ||
        rectangle.right > work.right || rectangle.bottom > work.bottom) return;

    std::error_code error;
    std::filesystem::create_directories("catalog", error);
    const auto write_number = [](const wchar_t* key, int value) {
        const std::wstring text = std::to_wstring(value);
        WritePrivateProfileStringW(L"MainWindow", key, text.c_str(),
                                   catalog_preferences_path());
    };
    write_number(L"Left", rectangle.left);
    write_number(L"Top", rectangle.top);
    write_number(L"Width", width);
    write_number(L"Height", height);
}

void restore_main_window_placement(HWND window) {
    constexpr int missing = -99999;
    const int left = GetPrivateProfileIntW(L"MainWindow", L"Left", missing,
                                           catalog_preferences_path());
    const int top = GetPrivateProfileIntW(L"MainWindow", L"Top", missing,
                                          catalog_preferences_path());
    const int width = GetPrivateProfileIntW(L"MainWindow", L"Width", missing,
                                            catalog_preferences_path());
    const int height = GetPrivateProfileIntW(L"MainWindow", L"Height", missing,
                                             catalog_preferences_path());
    if (left == missing || top == missing || width < 760 || height < 560 ||
        width > 10000 || height > 10000) return;
    RECT rectangle{left, top, left + width, top + height};
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    const HMONITOR handle = MonitorFromRect(&rectangle, MONITOR_DEFAULTTONULL);
    if (!handle || !GetMonitorInfoW(handle, &monitor)) return;
    const RECT& work = monitor.rcWork;
    if (rectangle.left < work.left || rectangle.top < work.top ||
        rectangle.right > work.right || rectangle.bottom > work.bottom) return;
    g_main_restoring_placement = true;
    SetWindowPos(window, nullptr, left, top, width, height,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    g_main_restoring_placement = false;
}

void layout_main_window(HWND window) {
    RECT client{};
    if (!GetClientRect(window, &client)) return;
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    constexpr int margin = 24;
    constexpr int gap = 26;
    constexpr int details_width = 350;
    const int content_width = std::max(300, width - margin * 2 - gap);
    const int list_width = std::max(300, content_width - details_width);
    const int details_x = margin + list_width + gap;
    const int content_bottom = std::max(330, height - 138);
    const int content_height = std::max(150, content_bottom - 164);

    if (g_search) MoveWindow(g_search, margin, 88, width - margin * 2, 32, TRUE);
    if (g_main_count) MoveWindow(g_main_count, margin, 135, 360, 24, TRUE);
    if (g_main_filter) MoveWindow(g_main_filter, std::max(margin + 260, width - margin - 160), 130, 160, 120, TRUE);
    if (g_list) MoveWindow(g_list, margin, 164, list_width, content_height, TRUE);
    if (g_details) MoveWindow(g_details, details_x, 164,
                              std::max(260, width - details_x - margin),
                              std::max(150, content_height - 80), TRUE);
    if (g_toggle) MoveWindow(g_toggle, details_x, 164 + content_height - 58,
                             165, 38, TRUE);
    if (HWND control = GetDlgItem(window, ID_REFRESH))
        MoveWindow(control, margin, height - 120, 110, 34, TRUE);
    if (HWND control = GetDlgItem(window, ID_LOGS))
        MoveWindow(control, margin + 126, height - 120, 110, 34, TRUE);
    if (HWND control = GetDlgItem(window, ID_CATALOG))
        MoveWindow(control, margin + 251, height - 120, 110, 34, TRUE);
    if (HWND control = GetDlgItem(window, ID_INSTALL))
        MoveWindow(control, details_x, height - 145, 165, 34, TRUE);
    if (HWND control = GetDlgItem(window, ID_REMOVE))
        MoveWindow(control, details_x + 180, height - 145, 165, 34, TRUE);
}


LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_CREATE:
        create_controls(window);
        load_main_selection();
        load_main_search();
        load_main_filter();
        layout_main_window(window);
        refresh_list();
        return 0;
    case WM_MOVE:
        if (IsWindowVisible(window)) save_main_window_placement(window);
        return 0;
    case WM_SIZE:
        layout_main_window(window);
        if (IsWindowVisible(window)) save_main_window_placement(window);
        return 0;
    case WM_GETMINMAXINFO: {
        auto* limits = reinterpret_cast<MINMAXINFO*>(lparam);
        limits->ptMinTrackSize.x = 760;
        limits->ptMinTrackSize.y = 560;
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wparam) == ID_SEARCH && HIWORD(wparam) == EN_CHANGE) {
            save_main_search();
            refresh_list();
            return 0;
        }
        if (LOWORD(wparam) == ID_MAIN_FILTER && HIWORD(wparam) == CBN_SELCHANGE) {
            save_main_filter();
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
        if (LOWORD(wparam) == ID_INSTALL) {
            const std::wstring folder = choose_mod_folder(window);
            if (folder.empty()) return 0;
            if (!g_manager.install_from_directory(std::filesystem::path(folder))) {
                MessageBoxW(window,
                    L"Installation failed. Open Logs for the exact reason and affected file path. "
                    L"Common causes include an invalid mod.ini, an existing mod ID, or a file access error.",
                    L"GMDmode", MB_OK | MB_ICONWARNING);
            } else {
                refresh_list();
                MessageBoxW(window, L"Mod installed successfully. It remains disabled until you enable it.",
                            L"GMDmode", MB_OK | MB_ICONINFORMATION);
            }
            return 0;
        }
        if (LOWORD(wparam) == ID_REMOVE) {
            const LRESULT selected = SendMessageW(g_list, LB_GETCURSEL, 0, 0);
            if (selected == LB_ERR ||
                static_cast<std::size_t>(selected) >= g_visible_mods.size()) {
                MessageBoxW(window, L"Select a mod first.", L"GMDmode",
                            MB_OK | MB_ICONINFORMATION);
                return 0;
            }
            const auto mod = g_visible_mods[static_cast<std::size_t>(selected)];
            const int answer = MessageBoxW(window,
                (L"Remove " + widen(mod.name) + L" permanently from the mods folder?").c_str(),
                L"Confirm mod removal", MB_YESNO | MB_ICONWARNING);
            if (answer != IDYES) return 0;

            if (g_loader.is_loaded(mod.id) && !g_loader.unload(mod.id)) {
                MessageBoxW(window, L"The mod could not be unloaded, so it was not removed.",
                            L"GMDmode", MB_OK | MB_ICONWARNING);
                return 0;
            }
            if (!g_manager.remove_mod(mod.id)) {
                if (mod.enabled) (void)g_loader.load(mod);
                MessageBoxW(window, L"Could not remove the mod folder. The mod's previous runtime state was restored when possible.",
                            L"GMDmode", MB_OK | MB_ICONWARNING);
            } else {
                refresh_list();
                MessageBoxW(window, L"Mod removed.", L"GMDmode",
                            MB_OK | MB_ICONINFORMATION);
            }
            return 0;
        }
        if (LOWORD(wparam) == ID_CATALOG) {
            if (!g_catalog_window || !IsWindow(g_catalog_window)) {
                g_catalog_window = CreateWindowExW(WS_EX_TOOLWINDOW,
                    L"GMDmodeCatalogWindow", L"GMDmode — Mod Catalog",
                    WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 800, 560,
                    window, nullptr, g_instance, nullptr);
            }
            if (g_catalog_window) {
                ShowWindow(g_catalog_window, SW_SHOW);
                SetForegroundWindow(g_catalog_window);
                refresh_catalog_list();
            }
            return 0;
        }
        if (LOWORD(wparam) == ID_LOGS) {
            if (!g_log_window || !IsWindow(g_log_window)) {
                g_log_window = CreateWindowExW(WS_EX_TOOLWINDOW, L"GMDmodeLogsWindow",
                    L"GMDmode — Logs", WS_OVERLAPPEDWINDOW,
                    CW_USEDEFAULT, CW_USEDEFAULT, 760, 480, window, nullptr,
                    g_instance, nullptr);
            }
            if (g_log_window) {
                ShowWindow(g_log_window, SW_SHOW);
                SetForegroundWindow(g_log_window);
                refresh_log_view();
            }
            return 0;
        }
        if (LOWORD(wparam) == ID_TOGGLE) {
            const LRESULT selected = SendMessageW(g_list, LB_GETCURSEL, 0, 0);
            if (selected != LB_ERR &&
                static_cast<std::size_t>(selected) < g_visible_mods.size()) {
                const auto mod = g_visible_mods[static_cast<std::size_t>(selected)];
                if (!mod.enabled) {
                    const int trust_answer = MessageBoxW(
                        window,
                        L"Enabling this mod will execute its native DLL inside the GMDmode process. "
                        L"Only continue if you trust the mod's source. Native DLLs can access files "
                        L"and resources available to this application. This does not load the mod "
                        L"into Geometry Dash.\n\nEnable this mod?",
                        L"Confirm native code execution",
                        MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);
                    if (trust_answer != IDYES) return 0;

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
    case WM_CLOSE:
        save_main_window_placement(window);
        if (g_catalog_install_running) {
            MessageBoxW(window, L"Please wait for the current installation to finish.",
                        L"GMDmode", MB_OK | MB_ICONINFORMATION);
            return 0;
        }
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        geode::Logger::write(geode::LogLevel::info, "GMDmode is shutting down.");
        if (g_log_window && IsWindow(g_log_window)) DestroyWindow(g_log_window);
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
    INITCOMMONCONTROLSEX controls{};
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_PROGRESS_CLASS;
    InitCommonControlsEx(&controls);
    const HRESULT com_result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool com_initialized = SUCCEEDED(com_result);
    if (!geode::Logger::set_file("logs/gmdmode.log")) {
        MessageBoxW(nullptr, L"Could not open logs/gmdmode.log. Logging will remain in memory only.",
                    L"GMDmode", MB_OK | MB_ICONWARNING);
    }
    geode::Logger::write(geode::LogLevel::info, "GMDmode started.");
    g_background = CreateSolidBrush(RGB(29, 32, 39));

    const wchar_t logs_class_name[] = L"GMDmodeLogsWindow";
    WNDCLASSW logs_class{};
    logs_class.lpfnWndProc = logs_window_proc;
    logs_class.hInstance = instance;
    logs_class.lpszClassName = logs_class_name;
    logs_class.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    logs_class.hbrBackground = g_background;
    if (!RegisterClassW(&logs_class)) {
        if (com_initialized) CoUninitialize();
        return 1;
    }

    const wchar_t catalog_class_name[] = L"GMDmodeCatalogWindow";
    WNDCLASSW catalog_class{};
    catalog_class.lpfnWndProc = catalog_window_proc;
    catalog_class.hInstance = instance;
    catalog_class.lpszClassName = catalog_class_name;
    catalog_class.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    catalog_class.hbrBackground = g_background;
    if (!RegisterClassW(&catalog_class)) {
        if (com_initialized) CoUninitialize();
        return 1;
    }

    const wchar_t class_name[] = L"GeodeManagerWindow";
    WNDCLASSW window_class{};
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = instance;
    window_class.lpszClassName = class_name;
    window_class.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    window_class.hbrBackground = g_background;
    window_class.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    if (!RegisterClassW(&window_class)) {
        if (com_initialized) CoUninitialize();
        return 1;
    }

    HWND window = CreateWindowExW(0, class_name, L"GMDmode — Mod Manager",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 880, 640,
        nullptr, nullptr, instance, nullptr);
    if (!window) {
        if (com_initialized) CoUninitialize();
        return 1;
    }

    g_main_window = window;
    restore_main_window_placement(window);
    ShowWindow(window, show_command);
    UpdateWindow(window);

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (message.message == WM_KEYDOWN &&
            GetAncestor(GetFocus(), GA_ROOT) == window) {
            if ((GetKeyState(VK_CONTROL) & 0x8000) &&
                message.wParam == 'L') {
                if (g_list && IsWindow(g_list)) SetFocus(g_list);
                continue;
            }
            if ((GetKeyState(VK_CONTROL) & 0x8000) &&
                message.wParam == 'D') {
                if (g_details && IsWindow(g_details) && IsWindowEnabled(g_details))
                    SetFocus(g_details);
                continue;
            }
            if ((GetKeyState(VK_CONTROL) & 0x8000) &&
                message.wParam == 'E') {
                if (g_toggle && IsWindow(g_toggle) && IsWindowEnabled(g_toggle))
                    SetFocus(g_toggle);
                continue;
            }
            if ((GetKeyState(VK_CONTROL) & 0x8000) &&
                (GetKeyState(VK_SHIFT) & 0x8000) &&
                message.wParam == 'F') {
                if (g_main_filter && IsWindow(g_main_filter)) SetFocus(g_main_filter);
                continue;
            }
            if ((GetKeyState(VK_CONTROL) & 0x8000) &&
                message.wParam == 'F') {
                if (g_search && IsWindow(g_search)) {
                    SetFocus(g_search);
                    SendMessageW(g_search, EM_SETSEL, 0, -1);
                }
                continue;
            }
            if (message.wParam == VK_ESCAPE && g_search && IsWindow(g_search)) {
                if (!get_text(g_search).empty()) {
                    SetWindowTextW(g_search, L"");
                    refresh_list();
                }
                continue;
            }
            if ((GetKeyState(VK_CONTROL) & 0x8000) &&
                message.wParam == '0') {
                if (g_search && IsWindow(g_search)) SetWindowTextW(g_search, L"");
                if (g_main_filter && IsWindow(g_main_filter)) {
                    SendMessageW(g_main_filter, CB_SETCURSEL, 0, 0);
                    save_main_filter();
                }
                if (g_search && IsWindow(g_search)) save_main_search();
                refresh_list();
                continue;
            }
            if ((GetKeyState(VK_CONTROL) & 0x8000) &&
                message.wParam >= '1' && message.wParam <= '3') {
                if (g_main_filter && IsWindow(g_main_filter)) {
                    const LRESULT filter_index =
                        static_cast<LRESULT>(message.wParam - '1');
                    SendMessageW(g_main_filter, CB_SETCURSEL,
                                 static_cast<WPARAM>(filter_index), 0);
                    save_main_filter();
                    refresh_list();
                }
                continue;
            }
            if (message.wParam == VK_F5) {
                refresh_list();
                continue;
            }
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (com_initialized) CoUninitialize();
    return static_cast<int>(message.wParam);
}

#endif
