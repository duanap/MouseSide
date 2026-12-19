// Compile the real implementation into a test-only translation unit so private
// window/hook callbacks can be exercised without exposing test APIs in the app.
#include "Common.h"
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <windowsx.h>
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace test {
bool keys[256]{};
std::vector<std::vector<INPUT>> batches;
int sendMode = 0; // 0=success, 1=failure, 2=partial first batch
int boxes = 0, menus = 0, adds = 0;
bool shellFails = false;
bool versionFails = false;
int iniWrites = 0, failIniWrite = 0;
bool replaceFails = false;
std::filesystem::path profile;
BOOL WINAPI WriteIni(LPCWSTR section, LPCWSTR key, LPCWSTR value, LPCWSTR path) {
    if (++iniWrites == failIniWrite) { SetLastError(ERROR_DISK_FULL); return FALSE; }
    return WritePrivateProfileStringW(section, key, value, path);
}
BOOL WINAPI ReplaceFile(LPCWSTR from, LPCWSTR to, DWORD flags) {
    if (replaceFails) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    return MoveFileExW(from, to, flags);
}
SHORT WINAPI Async(int vk) { return keys[vk & 255] ? SHORT(0x8000) : 0; }
UINT WINAPI Send(UINT count, LPINPUT inputs, int size) {
    if (size != sizeof(INPUT)) return 0;
    batches.emplace_back(inputs, inputs + count);
    if (sendMode == 1) { SetLastError(ERROR_ACCESS_DENIED); return 0; }
    if (sendMode == 2 && batches.size() == 1) return std::min(count, UINT(1));
    return count;
}
int WINAPI Box(HWND, LPCWSTR, LPCWSTR, UINT) { ++boxes; return IDOK; }
BOOL WINAPI Shell(DWORD message, PNOTIFYICONDATAW) {
    if (message == NIM_ADD) ++adds;
    return !shellFails && !(message == NIM_SETVERSION && versionFails);
}
int hookCalls = 0;
bool failHook = false;
HHOOK WINAPI Hook(int, HOOKPROC, HINSTANCE, DWORD) {
    ++hookCalls;
    return failHook ? nullptr : reinterpret_cast<HHOOK>(1);
}
BOOL WINAPI Unhook(HHOOK) { return TRUE; }
BOOL WINAPI Menu(HMENU, UINT, int, int, int, HWND, const RECT*) { ++menus; return TRUE; }
BOOL WINAPI Foreground(HWND) { return TRUE; }
BOOL WINAPI Show(HWND, int) { return TRUE; }
HRESULT WINAPI Folder(REFKNOWNFOLDERID, DWORD, HANDLE, PWSTR* out) {
    const auto str = profile.wstring();
    *out = static_cast<PWSTR>(CoTaskMemAlloc((str.size() + 1) * sizeof(wchar_t)));
    if (!*out) return E_OUTOFMEMORY;
    std::copy(str.c_str(), str.c_str() + str.size() + 1, *out);
    return S_OK;
}
void Check(bool ok, const char* what) { if (!ok) throw std::runtime_error(what); }
void Pump() { MSG msg{}; while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
    if (msg.message != WM_QUIT) { TranslateMessage(&msg); DispatchMessageW(&msg); }
} }
}

#define GetAsyncKeyState test::Async
#define WritePrivateProfileStringW test::WriteIni
#define MoveFileExW test::ReplaceFile
#define SendInput test::Send
#define MessageBoxW test::Box
#define Shell_NotifyIconW test::Shell
#define TrackPopupMenu test::Menu
#define SetForegroundWindow test::Foreground
#define ShowWindow test::Show
#define SHGetKnownFolderPath test::Folder
#define SetWindowsHookExW test::Hook
#define UnhookWindowsHookEx test::Unhook
#include "../src/platform/Startup.cpp"
#include "../src/core/Config.cpp"
#include "../src/core/KeyMapper.cpp"
#include "../src/core/MouseHook.cpp"
#include "../src/ui/Drawing.cpp"
#include "../src/ui/ShortcutRecorder.cpp"
#include "../src/ui/SettingsWindow.cpp"
#include "../src/platform/TrayUI.cpp"
#include "../src/main.cpp"

LRESULT CaptureKey(unsigned vk, bool up, bool pump = true) {
    KBDLLHOOKSTRUCT info{}; info.vkCode = vk;
    const LRESULT result = ms::settings::CaptureKeyProc(HC_ACTION, up ? WM_KEYUP : WM_KEYDOWN,
                                                       reinterpret_cast<LPARAM>(&info));
    if (pump) test::Pump();
    return result;
}
void BeginCapture() {
    using namespace ms::settings;
    g_capture = CaptureState{};
    g_capture.active = true;
    g_capture.hwnd = CreateWindowExW(0, ms::kCaptureClass, L"test", 0,
                                     0, 0, 340, 170, nullptr, nullptr, ms::g_hInst, nullptr);
    test::Check(g_capture.hwnd != nullptr, "capture test window creation");
}
bool HasEvent(WORD vk, bool up) {
    for (const auto& batch : test::batches) for (const auto& input : batch)
        if (input.ki.wVk == vk && bool(input.ki.dwFlags & KEYEVENTF_KEYUP) == up) return true;
    return false;
}
int wmain() {
    using namespace ms;
    test::profile = std::filesystem::temp_directory_path() /
                    (L"MouseSide-regression-" + std::to_wstring(GetCurrentProcessId()));
    std::filesystem::create_directories(test::profile);
    g_hInst = GetModuleHandleW(nullptr);
    RegisterHiddenClass(); settings::Register(g_hInst);
    g_hidden = CreateWindowExW(0, kHiddenClass, L"test", 0, 0, 0, 0, 0,
                               nullptr, nullptr, g_hInst, nullptr);
    config::ResetToDefault(g_config);
    int failures = 0, passed = 0;
    const auto run = [&](const char* name, auto fn) {
        try { fn(); ++passed; std::cout << "PASS " << name << '\n'; }
        catch (const std::exception& e) { ++failures; std::cout << "FAIL " << name << ": " << e.what() << '\n'; }
        test::Pump();
        if (settings::g_capture.active) settings::CaptureFinish(false);
        test::Pump();
        std::fill(std::begin(test::keys), std::end(test::keys), false);
        test::batches.clear(); test::sendMode = 0;
        test::iniWrites = test::failIniWrite = 0; test::replaceFails = false;
    };
    run("V4 tray double click opens settings", [&] {
        tray::Add(g_hidden, g_hInst);
        HiddenProc(g_hidden, WM_MS_TRAY, 0, MAKELPARAM(WM_LBUTTONDBLCLK, 1));
        test::Check(settings::g_hwnd != nullptr, "settings did not open");
    });
    run("V4 tray context menu is reachable", [&] {
        const int before = test::menus;
        HiddenProc(g_hidden, WM_MS_TRAY, 0, MAKELPARAM(WM_CONTEXTMENU, 1));
        test::Check(test::menus == before + 1, "menu did not open");
    });
    run("Explorer recreation re-registers tray", [&] {
        const int before = test::adds;
        HiddenProc(g_hidden, RegisterWindowMessageW(L"TaskbarCreated"), 0, 0);
        test::Check(test::adds == before + 1, "icon not re-added");
    });
    run("Legacy tray fallback still opens settings", [&] {
        settings::CloseAll(); test::versionFails = true; tray::Add(g_hidden, g_hInst);
        HiddenProc(g_hidden, WM_MS_TRAY, 1, WM_LBUTTONDBLCLK);
        const bool opened = settings::g_hwnd != nullptr;
        test::versionFails = false; tray::Restore();
        test::Check(opened, "legacy fallback ignored double click");
    });
    run("Failed tray recovery presents settings and an error", [&] {
        settings::CloseAll(); const int before = test::boxes; test::shellFails = true;
        HiddenProc(g_hidden, RegisterWindowMessageW(L"TaskbarCreated"), 0, 0);
        const bool shown = settings::g_hwnd && test::boxes == before + 1;
        test::shellFails = false; tray::Restore();
        test::Check(shown, "lost tray without an independent control surface");
    });
    run("Ctrl Shift S recording preserves modifiers and waits for release", [&] {
        BeginCapture(); CaptureKey(VK_LCONTROL, false); CaptureKey(VK_LSHIFT, false);
        CaptureKey('S', false);
        test::Check(settings::g_capture.hotkey.ctrl && settings::g_capture.hotkey.shift,
                    "recorded a bare key instead of Ctrl Shift S");
        test::Check(settings::g_capture.active, "finished before key releases");
        CaptureKey('S', true); CaptureKey(VK_LCONTROL, true); CaptureKey(VK_LSHIFT, true);
        test::Check(!settings::g_capture.active, "recording did not finish");
    });
    run("Released modifier is excluded from recording", [&] {
        BeginCapture(); CaptureKey(VK_RCONTROL, false); CaptureKey(VK_RCONTROL, true);
        CaptureKey(VK_RWIN, false); CaptureKey('D', false);
        test::Check(!settings::g_capture.hotkey.ctrl && settings::g_capture.hotkey.win,
                    "right Win or released Ctrl recorded incorrectly");
        CaptureKey('D', true); CaptureKey(VK_RWIN, true);
    });
    run("Ctrl Backspace is recordable", [&] {
        BeginCapture(); CaptureKey(VK_LCONTROL, false); CaptureKey(VK_BACK, false);
        test::Check(settings::g_capture.hotkey.vk == VK_BACK && settings::g_capture.hotkey.ctrl,
                    "Backspace cancelled recording");
        CaptureKey(VK_BACK, true); CaptureKey(VK_LCONTROL, true);
    });
    run("Recording includes a Ctrl held before capture starts", [&] {
        test::keys[VK_RCONTROL] = true;
        settings::CaptureStart(settings::g_hwnd, settings::kIdCombo4);
        CaptureKey('S', false);
        test::Check(settings::g_capture.hotkey.ctrl, "initially held Ctrl was omitted");
        CaptureKey('S', true);
        test::Check(!settings::g_capture.active, "waited for a modifier that was never swallowed");
    });
    run("Released preheld modifier aliases do not contaminate recording", [&] {
        test::keys[VK_CONTROL] = test::keys[VK_RCONTROL] = true;
        settings::CaptureStart(settings::g_hwnd, settings::kIdCombo4);
        test::keys[VK_CONTROL] = test::keys[VK_RCONTROL] = false;
        CaptureKey(VK_RCONTROL, true); CaptureKey('S', false); CaptureKey('S', true);
        test::Check(g_config.button4.kind == ActionKind::Custom &&
                    g_config.button4.hotkey.vk == 'S' && !g_config.button4.hotkey.ctrl,
                    "released Ctrl alias remained stuck in recording state");
    });
    run("Escape cancels without changing mappings", [&] {
        BeginCapture(); CaptureKey(VK_ESCAPE, false); CaptureKey(VK_ESCAPE, true);
        test::Check(!settings::g_capture.active && settings::g_capture.hotkey.IsEmpty(),
                    "Escape did not cancel");
    });
    run("Escape can cancel a captured chord before release", [&] {
        g_config.button4 = Mapping{ActionKind::Preset, PresetAction::Paste, {}};
        settings::CaptureStart(settings::g_hwnd, settings::kIdCombo4);
        CaptureKey(VK_LCONTROL, false); CaptureKey('S', false); CaptureKey(VK_ESCAPE, false);
        CaptureKey(VK_ESCAPE, true); CaptureKey('S', true); CaptureKey(VK_LCONTROL, true);
        test::Check(!settings::g_capture.active && g_config.button4.kind == ActionKind::Preset &&
                    g_config.button4.preset == PresetAction::Paste, "cancelled chord was saved");
    });
    run("Window-close cancellation drains swallowed key releases", [&] {
        BeginCapture(); CaptureKey(VK_LWIN, false);
        settings::CaptureProc(settings::g_capture.hwnd, WM_CLOSE, 0, 0);
        test::Check(settings::g_capture.active, "close removed hook before swallowed Win release");
        test::Check(CaptureKey('A', false) == 0 && CaptureKey('A', true) == 0,
                    "cancelled recording blocked fresh keyboard input");
        CaptureKey(VK_LWIN, true);
        test::Check(!settings::g_capture.active, "close did not finish after Win release");
    });
    run("Timeout cancellation drains swallowed key releases", [&] {
        BeginCapture(); CaptureKey(VK_LCONTROL, false);
        settings::CaptureProc(settings::g_capture.hwnd, WM_TIMER, 1, 0);
        test::Check(settings::g_capture.active, "timeout removed hook before swallowed Ctrl release");
        CaptureKey(VK_LCONTROL, true);
        test::Check(!settings::g_capture.active, "timeout did not finish after Ctrl release");
    });
    run("Closing settings during cancelled release drain keeps cleanup alive", [&] {
        settings::CaptureStart(settings::g_hwnd, settings::kIdCombo4);
        CaptureKey(VK_LCONTROL, false);
        settings::CaptureProc(settings::g_capture.hwnd, WM_CLOSE, 0, 0);
        DestroyWindow(settings::g_hwnd);
        test::Check(settings::g_capture.active && IsWindow(settings::g_capture.hwnd),
                    "settings teardown destroyed pending release drain");
        test::Check(CaptureKey(VK_LCONTROL, true) == 1 && !settings::g_capture.active,
                    "pending Ctrl release leaked or did not clean up");
        settings::Show(g_hidden);
    });
    run("Late Escape overrides an already queued successful result", [&] {
        g_config.button4 = Mapping{ActionKind::Preset, PresetAction::Paste, {}};
        settings::CaptureStart(settings::g_hwnd, settings::kIdCombo4);
        CaptureKey(VK_LCONTROL, false, false); CaptureKey('S', false, false);
        CaptureKey('S', true, false); CaptureKey(VK_LCONTROL, true, false);
        CaptureKey(VK_ESCAPE, false, false); test::Pump(); CaptureKey(VK_ESCAPE, true);
        test::Check(!settings::g_capture.active && g_config.button4.kind == ActionKind::Preset,
                    "queued success ignored a later cancellation");
    });
    run("Copy keeps a physically held right Ctrl down", [&] {
        test::keys[VK_RCONTROL] = test::keys[VK_CONTROL] = true;
        keymap::Execute(Mapping{ActionKind::Preset, PresetAction::Copy, {}});
        test::Check(!HasEvent(VK_CONTROL, true) && !HasEvent(VK_RCONTROL, true) &&
                    !HasEvent(VK_LCONTROL, true), "released the user's held Ctrl");
        test::Check(HasEvent('C', false) && HasEvent('C', true), "copy key not balanced");
    });
    run("Unwanted right Win is released and restored", [&] {
        test::keys[VK_RWIN] = true;
        keymap::Execute(Mapping{ActionKind::Preset, PresetAction::Copy, {}});
        const std::vector<std::pair<WORD, bool>> wanted = {
            {VK_RWIN, true}, {VK_LCONTROL, false}, {'C', false},
            {'C', true}, {VK_LCONTROL, true}, {VK_RWIN, false}};
        std::vector<std::pair<WORD, bool>> actual;
        for (const auto& batch : test::batches) for (const auto& input : batch)
            actual.emplace_back(input.ki.wVk, (input.ki.dwFlags & KEYEVENTF_KEYUP) != 0);
        test::Check(actual == wanted, "right Win release/shortcut/restore ordering is incorrect");
    });
    run("Held main key does not create an extra unmodified keypress", [&] {
        test::keys['C'] = true;
        keymap::Execute(Mapping{ActionKind::Preset, PresetAction::Copy, {}});
        int downs = 0, ups = 0;
        for (const auto& batch : test::batches) for (const auto& input : batch)
            if (input.ki.wVk == 'C') { if (input.ki.dwFlags & KEYEVENTF_KEYUP) ++ups; else ++downs; }
        test::Check(downs == 1 && ups == 0, "released and re-pressed the user's main key");
    });
    run("Modifier-only INI shortcut is rejected", [&] {
        Mapping mapping{};
        test::Check(!DeserializeMapping(L"custom:17", mapping), "Ctrl alone accepted as a shortcut main key");
    });
    run("Extended navigation keys carry extended flags", [&] {
        keymap::Execute(Mapping{ActionKind::Custom, PresetAction::Copy, {VK_LEFT, false, false, false, false}});
        test::Check(!test::batches.empty(), "no input");
        for (const auto& in : test::batches.front()) if (in.ki.wVk == VK_LEFT)
            test::Check(in.ki.dwFlags & KEYEVENTF_EXTENDEDKEY, "missing extended-key flag");
    });
    run("Input failure pauses mapping and reports once", [&] {
        g_config.enabled = true; test::sendMode = 1; const int before = test::boxes;
        HiddenProc(g_hidden, WM_MS_EXEC_MAPPING, 0, 0);
        test::Check(g_config.enabled && !MappingActive() && test::boxes == before + 1, "input failure was ignored");
        HiddenProc(g_hidden, WM_MS_EXEC_MAPPING, 0, 0);
        test::Check(test::boxes == before + 1, "queued mappings repeated the error");
    });
    run("Saving unrelated preferences preserves runtime pause", [&] {
        g_config.enabled = true;
        g_runtimePaused = true;
        ApplyConfig();
        AppConfig disk{};
        config::Load(disk);
        test::Check(!MappingActive() && disk.enabled, "temporary pause persisted");
        SetMappingEnabled(true);
        test::Check(MappingActive(), "manual resume failed");
    });
    run("Wake replaces an existing hook without saving", [&] {
        mousehook::Install(g_hidden);
        const int before = test::hookCalls;
        HiddenProc(g_hidden, WM_POWERBROADCAST, PBT_APMRESUMEAUTOMATIC, 0);
        test::Check(test::hookCalls == before + 1 && mousehook::Installed() &&
                    test::iniWrites == 0, "stale hook or unnecessary save");
    });
    run("Failed wake can be recovered from tray", [&] {
        test::failHook = true;
        HiddenProc(g_hidden, WM_POWERBROADCAST, PBT_APMRESUMEAUTOMATIC, 0);
        test::failHook = false;
        test::Check(!MappingActive() && g_config.enabled, "wake failure not isolated");
        HiddenProc(g_hidden, WM_COMMAND, kMenuToggle, 0);
        test::Check(MappingActive() && mousehook::Installed(), "tray recovery failed");
    });
    run("Wake respects manual pause", [&] {
        SetMappingEnabled(false);
        HiddenProc(g_hidden, WM_POWERBROADCAST, PBT_APMRESUMEAUTOMATIC, 0);
        test::Check(!MappingActive() && !g_config.enabled, "manual pause lost");
        SetMappingEnabled(true);
    });
    run("Pause preserves the swallowed down-up pair", [&] {
        mousehook::Uninstall(); mousehook::g_target = g_hidden;
        mousehook::SetMappings(g_config.button4, g_config.button5);
        mousehook::SetEnabled(true);
        MSLLHOOKSTRUCT info{}; info.mouseData = DWORD(XBUTTON1) << 16;
        test::Check(mousehook::LowLevelMouseProc(HC_ACTION, WM_XBUTTONDOWN,
                    reinterpret_cast<LPARAM>(&info)) == 1, "down was not blocked");
        mousehook::SetEnabled(false);
        test::Check(mousehook::LowLevelMouseProc(HC_ACTION, WM_XBUTTONUP,
                    reinterpret_cast<LPARAM>(&info)) == 1, "orphan up leaked after pause");
    });
    run("Failed mapping message leaves the original side key available", [&] {
        mousehook::Uninstall(); mousehook::g_target = reinterpret_cast<HWND>(1);
        mousehook::SetMappings(g_config.button4, g_config.button5);
        mousehook::SetEnabled(true);
        MSLLHOOKSTRUCT info{}; info.mouseData = DWORD(XBUTTON1) << 16;
        const LRESULT blocked = mousehook::LowLevelMouseProc(HC_ACTION, WM_XBUTTONDOWN,
                                    reinterpret_cast<LPARAM>(&info));
        mousehook::LowLevelMouseProc(HC_ACTION, WM_XBUTTONUP, reinterpret_cast<LPARAM>(&info));
        test::Check(blocked == 0, "failed PostMessage swallowed the side key");
    });
    run("Partial input attempts modifier cleanup", [&] {
        test::sendMode = 2;
        keymap::Execute(Mapping{ActionKind::Preset, PresetAction::Copy, {}});
        test::Check(test::batches.size() == 2 && test::batches[1].size() == 1 &&
                    test::batches[1][0].ki.wVk == VK_LCONTROL &&
                    (test::batches[1][0].ki.dwFlags & KEYEVENTF_KEYUP),
                    "partial input did not release the injected Ctrl");
    });
    run("Partial input restores a neutralized held modifier", [&] {
        test::keys[VK_RSHIFT] = true; test::sendMode = 2;
        keymap::Execute(Mapping{ActionKind::Preset, PresetAction::Copy, {}});
        test::Check(test::batches.size() == 2 && test::batches[1].size() == 1 &&
                    test::batches[1][0].ki.wVk == VK_RSHIFT &&
                    !(test::batches[1][0].ki.dwFlags & KEYEVENTF_KEYUP),
                    "partial input did not restore held right Shift");
    });
    run("Read-only INI save fails and preserves old mapping", [&] {
        config::ResetToDefault(g_config); test::Check(config::Save(g_config), "initial save");
        const auto path = config::Path();
        test::Check(SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY), "mark INI readonly");
        auto changed = g_config; changed.button4.preset = PresetAction::Cut;
        const bool saved = config::Save(changed);
        SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
        test::Check(!saved, "save falsely reported success");
        AppConfig reloaded{}; config::Load(reloaded);
        test::Check(reloaded.button4.preset == PresetAction::Paste, "readonly config was altered");
        test::Check(std::distance(std::filesystem::directory_iterator(
                    std::filesystem::path(path).parent_path()),
                    std::filesystem::directory_iterator{}) == 1, "readonly save left a temporary file");
    });
    run("Configuration update surfaces save failure", [&] {
        const auto path = config::Path(); SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY);
        const int before = test::boxes; ApplyConfig();
        SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
        test::Check(test::boxes == before + 1, "save failure was hidden");
    });
    run("Invalid Enabled values use the documented default", [&] {
        config::ResetToDefault(g_config); test::Check(config::Save(g_config), "initial save");
        for (const auto* invalid : {L"not-a-bool", L"2", L"-1", L""}) {
            test::Check(WritePrivateProfileStringW(L"MouseSide", L"Enabled", invalid,
                        config::Path().c_str()), "write invalid Enabled");
            AppConfig loaded{}; config::Load(loaded);
            test::Check(loaded.enabled, "invalid Enabled disabled mappings instead of using default");
        }
    });
    run("Valid and missing Enabled values load correctly", [&] {
        for (const auto* value : {L"0", L"1", static_cast<const wchar_t*>(nullptr)}) {
            test::Check(WritePrivateProfileStringW(L"MouseSide", L"Enabled", value,
                        config::Path().c_str()), "write Enabled");
            AppConfig loaded{}; config::Load(loaded);
            test::Check(loaded.enabled == (!value || value[0] == L'1'), "incorrect Enabled value");
        }
    });
    run("Mid-save failure preserves the previous complete config", [&] {
        config::ResetToDefault(g_config); test::Check(config::Save(g_config), "initial save");
        auto changed = g_config; changed.enabled = false;
        changed.button4.preset = PresetAction::Cut; changed.button5.preset = PresetAction::Redo;
        test::iniWrites = 0; test::failIniWrite = 4;
        const bool saved = config::Save(changed); test::failIniWrite = 0;
        AppConfig loaded{}; config::Load(loaded);
        test::Check(!saved && loaded.enabled && loaded.button4.preset == PresetAction::Paste &&
                    loaded.button5.preset == PresetAction::Copy, "failed save persisted partial settings");
        test::Check(std::distance(std::filesystem::directory_iterator(
                    std::filesystem::path(config::Path()).parent_path()),
                    std::filesystem::directory_iterator{}) == 1, "failed save left a temporary file");
    });
    run("Replacement failure preserves config and cleans temporary files", [&] {
        config::ResetToDefault(g_config); test::Check(config::Save(g_config), "initial save");
        auto changed = g_config; changed.enabled = false; changed.button4.preset = PresetAction::Cut;
        test::replaceFails = true; const bool saved = config::Save(changed); test::replaceFails = false;
        AppConfig loaded{}; config::Load(loaded);
        test::Check(!saved && loaded.enabled && loaded.button4.preset == PresetAction::Paste,
                    "replacement failure changed the original file");
        test::Check(std::distance(std::filesystem::directory_iterator(
                    std::filesystem::path(config::Path()).parent_path()),
                    std::filesystem::directory_iterator{}) == 1, "replacement failure left a temporary file");
    });
    run("Successful save replaces all settings and preserves other INI keys", [&] {
        test::Check(WritePrivateProfileStringW(L"Extra", L"Keep", L"yes", config::Path().c_str()),
                    "write unrelated key");
        auto changed = g_config; changed.enabled = false;
        changed.button4 = Mapping{ActionKind::Custom, PresetAction::Copy, {'S', true, false, true, false}};
        changed.button5 = Mapping{ActionKind::Original, PresetAction::Copy, {}};
        test::Check(config::Save(changed), "save changed config");
        AppConfig loaded{}; config::Load(loaded);
        test::Check(!loaded.enabled && loaded.button4.kind == ActionKind::Custom &&
                    loaded.button4.hotkey.vk == 'S' && loaded.button4.hotkey.ctrl &&
                    loaded.button4.hotkey.shift && loaded.button5.kind == ActionKind::Original,
                    "saved config did not round trip");
        wchar_t extra[16]{};
        GetPrivateProfileStringW(L"Extra", L"Keep", L"", extra, 16, config::Path().c_str());
        test::Check(std::wstring(extra) == L"yes", "unrelated INI keys were removed");
    });
    run("Queued second recording cannot overwrite the first capture result", [&] {
        config::ResetToDefault(g_config); settings::RefreshFromConfig();
        settings::CaptureStart(settings::g_hwnd, settings::kIdCombo4);
        CaptureKey(VK_LCONTROL, false, false); CaptureKey('S', false, false);
        CaptureKey('S', true, false); CaptureKey(VK_LCONTROL, true, false);
        PostMessageW(settings::g_hwnd, WM_COMMAND, MAKEWPARAM(settings::kIdBtn5Record, BN_CLICKED), 0);
        test::Pump();
        test::Check(g_config.button4.kind == ActionKind::Custom && g_config.button4.hotkey.vk == 'S' &&
                    g_config.button4.hotkey.ctrl && g_config.button5.kind == ActionKind::Preset &&
                    settings::g_capture.active, "first result used the next capture's global state");
        CaptureKey('D', false); CaptureKey('D', true);
        test::Check(g_config.button4.hotkey.vk == 'S' && g_config.button5.kind == ActionKind::Custom &&
                    g_config.button5.hotkey.vk == 'D', "second recording overwrote the first mapping");
    });
    run("Pause disables mapping controls and resume restores them", [&] {
        settings::Show(g_hidden);
        SetMappingEnabled(false);
        HWND combo = GetDlgItem(settings::g_hwnd, settings::kIdCombo4);
        HWND record = GetDlgItem(settings::g_hwnd, settings::kIdBtn5Record);
        test::Check(combo && record && !IsWindowEnabled(combo) && !IsWindowEnabled(record), "pause UI mismatch");
        SetMappingEnabled(true);
        test::Check(IsWindowEnabled(combo) && IsWindowEnabled(record), "resume UI mismatch");
    });
    run("Polished controls paint distinct states at five native DPI scales", [&] {
        using namespace settings;
        struct PaintSurface {
            HDC dc=CreateCompatibleDC(nullptr);
            HBITMAP bitmap{};
            HGDIOBJ previous{};
            PaintSurface() {
                BITMAPINFO info{};
                info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
                info.bmiHeader.biWidth=260; info.bmiHeader.biHeight=-90;
                info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32;
                void* pixels=nullptr;
                bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
                if(bitmap) previous=SelectObject(dc,bitmap);
            }
            ~PaintSurface() {
                if(previous) SelectObject(dc,previous);
                if(bitmap) DeleteObject(bitmap);
                if(dc) DeleteDC(dc);
            }
        } surface;
        test::Check(surface.dc&&surface.bitmap&&VectorDrawingReady(),"Win32 vector rendering unavailable");
        const auto font=static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        const HWND done=GetDlgItem(settings::g_hwnd,kIdDone);
        const HWND combo=GetDlgItem(settings::g_hwnd,kIdCombo4);
        test::Check(done&&combo,"native button controls missing");
        for(const auto dpi:{96U,120U,144U,168U,192U}) for(bool dark:{false,true}) {
            const Canvas c{surface.dc,dpi,PaletteFor(dark),font,font,font};
            DRAWITEMSTRUCT item{};
            item.CtlType=ODT_BUTTON; item.CtlID=kIdDone;
            item.hwndItem=done; item.hDC=surface.dc;
            item.rcItem=c.box(0,0,111,36);
            const auto color=[&](bool hovered,UINT state) {
                item.itemState=state;
                c.button(item,hovered);
                GdiFlush();
                return GetPixel(surface.dc,c.px(10),c.px(18));
            };
            const auto idle=color(false,0),hover=color(true,0),press=color(true,ODS_SELECTED);
            test::Check(idle!=hover&&hover!=press&&idle!=press,"primary paint states are indistinguishable");
            item.CtlID=kIdCombo4; item.hwndItem=combo; item.rcItem=c.box(0,0,102,30);
            test::Check(color(false,ODS_DISABLED)==color(true,ODS_DISABLED),"disabled control changed with hover");
        }
    });
    run("Done closes only settings", [&] {
        HWND window = settings::g_hwnd;
        SendMessageW(window, WM_COMMAND, MAKEWPARAM(settings::kIdDone, BN_CLICKED), 0);
        test::Check(window && !IsWindow(window) && IsWindow(g_hidden), "Done action failed");
        settings::Show(g_hidden);
    });
    run("Settings has an exit route independent of tray", [&] {
        settings::Show(g_hidden); HWND exitButton = nullptr;
        for (HWND child = GetWindow(settings::g_hwnd, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
            wchar_t text[64]{}; GetWindowTextW(child, text, 64);
            if (std::wstring(text) == L"退出程序") exitButton = child;
        }
        test::Check(exitButton != nullptr, "settings has no exit button");
        SendMessageW(settings::g_hwnd, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(exitButton), BN_CLICKED),
                     reinterpret_cast<LPARAM>(exitButton));
        test::Pump();
        test::Check(!IsWindow(g_hidden), "exit button did not terminate app windows");
    });
    if (IsWindow(g_hidden)) DestroyWindow(g_hidden);
    std::filesystem::remove_all(test::profile);
    std::cout << passed << " passed, " << failures << " failed\n";
    return failures ? 1 : 0;
}
