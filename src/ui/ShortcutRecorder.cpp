#include "ShortcutRecorder.h"
#include "SettingsWindow.h"
#include "KeyMapper.h"
#include <algorithm>
#include <iterator>

namespace ms::settings {
namespace {
HINSTANCE recorderInstance{};
UINT recorderDpi=96;
Palette recorderColors{};
HBRUSH recorderBrush{};
// ---- 快捷键录制 ----
struct CaptureState {
    HWND hwnd = nullptr;
    HWND owner = nullptr;
    HHOOK hook = nullptr;
    Hotkey hotkey{};
    bool active = false;
    bool down[256]{};
    bool initiallyDown[256]{};
    bool swallowed[256]{};
    bool ending = false;
    bool success = false;
    bool finishQueued = false;
    int targetCombo = 0;  // 录制结果写入哪个侧键（kIdCombo4 / kIdCombo5）
};
CaptureState g_capture{};

bool KeyDownNow(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

}
void SetRecorderStyle(HINSTANCE instance, UINT dpi, Palette palette, HBRUSH background) {
    recorderInstance=instance;
    recorderDpi=dpi;
    recorderColors=palette;
    recorderBrush=background;
}

// ---- 快捷键录制窗口 ----
void CaptureFinish(bool ok);
void CaptureUpdateDisplay();
void CaptureRequestCancel();
constexpr UINT kCaptureUpdate = WM_APP + 20;
constexpr UINT kCaptureFinish = WM_APP + 21;
constexpr UINT kCaptureCancel = WM_APP + 22;

bool CaptureDrained() {
    return std::none_of(std::begin(g_capture.swallowed), std::end(g_capture.swallowed),
                        [](bool value) { return value; });
}

void QueueCaptureFinish() {
    if (g_capture.ending && !g_capture.finishQueued && CaptureDrained()) {
        g_capture.finishQueued = true;
        PostMessageW(g_capture.hwnd, kCaptureFinish, 0, 0);
    }
}

Hotkey CaptureModifiers() {
    const auto* down = g_capture.down;
    return Hotkey{0,
        down[VK_CONTROL] || down[VK_LCONTROL] || down[VK_RCONTROL],
        down[VK_MENU] || down[VK_LMENU] || down[VK_RMENU],
        down[VK_SHIFT] || down[VK_LSHIFT] || down[VK_RSHIFT],
        down[VK_LWIN] || down[VK_RWIN]};
}

LRESULT CALLBACK CaptureProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case kCaptureUpdate:
            CaptureUpdateDisplay();
            if (!g_capture.ending || g_capture.success) SetTimer(hwnd, 1, 15000, nullptr);
            return 0;
        case kCaptureFinish:
            g_capture.finishQueued = false;
            if (CaptureDrained()) CaptureFinish(g_capture.success);
            return 0;
        case kCaptureCancel:
            CaptureRequestCancel();
            return 0;
        case WM_CREATE: {
            ThemeCaption(hwnd);
            HWND tip = CreateWindowW(L"STATIC", L"请按下要使用的快捷键组合…",
                                     WS_CHILD | WS_VISIBLE | SS_CENTER,
                                     0, 0, 0, 0, hwnd, nullptr, recorderInstance, nullptr);
            HWND display = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_CENTER,
                                         0, 0, 0, 0, hwnd,
                                         reinterpret_cast<HMENU>(static_cast<UINT_PTR>(2)),
                                         recorderInstance, nullptr);
            HWND hint = CreateWindowW(L"STATIC", L"Esc 取消，15 秒无操作自动取消",
                                      WS_CHILD | WS_VISIBLE | SS_CENTER,
                                      0, 0, 0, 0, hwnd, nullptr, recorderInstance, nullptr);
            HFONT regular = MakeFont(9, false, recorderDpi);
            HFONT big = MakeFont(14, true, recorderDpi);
            SendMessageW(tip, WM_SETFONT, reinterpret_cast<WPARAM>(regular), TRUE);
            SendMessageW(hint, WM_SETFONT, reinterpret_cast<WPARAM>(regular), TRUE);
            SendMessageW(display, WM_SETFONT, reinterpret_cast<WPARAM>(big), TRUE);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(regular));
            SetWindowLongPtrW(hwnd, 0, reinterpret_cast<LONG_PTR>(big));

            const int w = MulDiv(340, static_cast<int>(recorderDpi), 96);
            MoveWindow(tip, 0, MulDiv(24, static_cast<int>(recorderDpi), 96), w,
                       MulDiv(20, static_cast<int>(recorderDpi), 96), TRUE);
            MoveWindow(display, 0, MulDiv(58, static_cast<int>(recorderDpi), 96), w,
                       MulDiv(34, static_cast<int>(recorderDpi), 96), TRUE);
            MoveWindow(hint, 0, MulDiv(112, static_cast<int>(recorderDpi), 96), w,
                       MulDiv(20, static_cast<int>(recorderDpi), 96), TRUE);
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HDC dc = reinterpret_cast<HDC>(wp);
            SetBkColor(dc, recorderColors.bg);
            SetTextColor(dc, recorderColors.ink);
            return reinterpret_cast<LRESULT>(
                recorderBrush ? recorderBrush : reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
        }
        case WM_ERASEBKGND: {
            HDC dc = reinterpret_cast<HDC>(wp);
            RECT rect{};
            GetClientRect(hwnd, &rect);
            FillRect(dc, &rect,
                     recorderBrush ? recorderBrush : reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
            return 1;
        }
        case WM_TIMER:
            if (wp == 1) {
                KillTimer(hwnd, 1);
                CaptureRequestCancel();
            }
            return 0;
        case WM_DESTROY: {
            HFONT regular = reinterpret_cast<HFONT>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
            HFONT big = reinterpret_cast<HFONT>(GetWindowLongPtrW(hwnd, 0));
            if (regular) DeleteObject(regular);
            if (big) DeleteObject(big);
            return 0;
        }
        case WM_CLOSE:
            CaptureRequestCancel();
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void CaptureUpdateDisplay() {
    if (!g_capture.hwnd) return;
    HWND display = GetDlgItem(g_capture.hwnd, 2);
    if (!display) return;
    if (g_capture.hotkey.IsEmpty()) {
        std::wstring text;
        const Hotkey mods = CaptureModifiers();
        if (mods.ctrl) text += L"Ctrl + ";
        if (mods.alt) text += L"Alt + ";
        if (mods.shift) text += L"Shift + ";
        if (mods.win) text += L"Win + ";
        text += L"…";
        SetWindowTextW(display, text.c_str());
    } else {
        SetWindowTextW(display, keymap::HotkeyText(g_capture.hotkey).c_str());
    }
}

LRESULT CALLBACK CaptureKeyProc(int nCode, WPARAM wp, LPARAM lp) {
    if (nCode == HC_ACTION && g_capture.active) {
        const auto* info = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lp);
        if ((info->flags & LLKHF_INJECTED) || info->vkCode > 255)
            return CallNextHookEx(g_capture.hook, nCode, wp, lp);
        const bool isUp = (wp == WM_KEYUP || wp == WM_SYSKEYUP);
        const unsigned vk = info->vkCode;
        if (g_capture.ending && !g_capture.success) {
            // Cancelled recording only drains keys it already swallowed.
            // New keyboard input passes through even if a held key never releases.
            const bool block = g_capture.swallowed[vk];
            if (isUp && block) {
                g_capture.swallowed[vk] = false;
                g_capture.down[vk] = false;
                QueueCaptureFinish();
            }
            return block ? 1 : CallNextHookEx(g_capture.hook, nCode, wp, lp);
        }
        const bool passthrough = g_capture.initiallyDown[vk];
        g_capture.down[vk] = !isUp;
        if (isUp) {
            g_capture.initiallyDown[vk] = false;
            g_capture.swallowed[vk] = false;
        } else if (!passthrough) {
            g_capture.swallowed[vk] = true;
        }
        if (!isUp && vk == VK_ESCAPE) {
            g_capture.ending = true;
            g_capture.success = false;
            PostMessageW(g_capture.hwnd, kCaptureCancel, 0, 0);
        } else if (!g_capture.ending && !isUp && !passthrough) {
            if (!IsModifierKey(vk)) {
                g_capture.hotkey = CaptureModifiers();
                g_capture.hotkey.vk = vk;
                g_capture.ending = true;
                g_capture.success = true;
            }
        }
        // Do no UI/resource work in this hook. Drain swallowed key releases
        // before uninstalling it so captured Win/Alt combinations cannot leak.
        PostMessageW(g_capture.hwnd, kCaptureUpdate, 0, 0);
        QueueCaptureFinish();
        if (!passthrough) return 1;
    }
    return CallNextHookEx(g_capture.hook, nCode, wp, lp);
}

void CaptureFinish(bool ok) {
    if (!g_capture.active) return;
    const CaptureResult result{g_capture.targetCombo, g_capture.hotkey};
    g_capture.active = false;
    if (g_capture.hook) {
        UnhookWindowsHookEx(g_capture.hook);
        g_capture.hook = nullptr;
    }
    if (g_capture.hwnd) {
        KillTimer(g_capture.hwnd, 1);
        DestroyWindow(g_capture.hwnd);
        g_capture.hwnd = nullptr;
    }
    HWND owner = g_capture.owner;
    g_capture.owner = nullptr;
    if (owner) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
        // Deliver a snapshot synchronously; a subsequent recording must not
        // replace the result or inherit a queued cancellation.
        SendMessageW(owner, WM_MS_CAPTURE_RESULT, ok ? 1 : 0,
                     reinterpret_cast<LPARAM>(&result));
    }
}

void CaptureRequestCancel() {
    if (!g_capture.active) return;
    g_capture.ending = true;
    g_capture.success = false;
    KillTimer(g_capture.hwnd, 1);
    if (CaptureDrained()) {
        CaptureFinish(false);
        return;
    }
    ShowWindow(g_capture.hwnd, SW_HIDE);
    if (g_capture.owner) {
        EnableWindow(g_capture.owner, TRUE);
        SetForegroundWindow(g_capture.owner);
        RefreshFromConfig();
    }
}

void CaptureStart(HWND owner, int targetCombo) {
    if (g_capture.active) return;

    g_capture = CaptureState{};
    g_capture.owner = owner;
    g_capture.targetCombo = targetCombo;
    g_capture.hotkey = Hotkey{};
    g_capture.active = true;
    for (unsigned vk = 1; vk < 256; ++vk) {
        // Generic modifier aliases are not distinct physical keys. LL events
        // report the sided key, so avoid a stale second copy in the snapshot.
        if (vk == VK_CONTROL || vk == VK_MENU || vk == VK_SHIFT) continue;
        g_capture.down[vk] = KeyDownNow(static_cast<int>(vk));
        g_capture.initiallyDown[vk] = g_capture.down[vk];
    }

    g_capture.hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, kCaptureClass, L"录制快捷键",
                                     WS_POPUP | WS_CAPTION | WS_SYSMENU,
                                     CW_USEDEFAULT, CW_USEDEFAULT, 340, 170,
                                     GetWindow(owner, GW_OWNER) ? GetWindow(owner, GW_OWNER) : owner,
                                     nullptr, recorderInstance, nullptr);
    if (!g_capture.hwnd) {
        g_capture.active = false;
        return;
    }

    const int w = MulDiv(340, static_cast<int>(recorderDpi), 96);
    const int h = MulDiv(170, static_cast<int>(recorderDpi), 96);
    RECT rect{0, 0, w, h};
    AdjustWindowRectEx(&rect, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME);
    SetWindowPos(g_capture.hwnd, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
                 SWP_NOMOVE | SWP_NOZORDER);

    // 居中于设置窗口
    RECT ownerRect{};
    GetWindowRect(owner, &ownerRect);
    const int x = ownerRect.left + ((ownerRect.right - ownerRect.left) - (rect.right - rect.left)) / 2;
    const int y = ownerRect.top + ((ownerRect.bottom - ownerRect.top) - (rect.bottom - rect.top)) / 2;
    SetWindowPos(g_capture.hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

    g_capture.hook = SetWindowsHookExW(WH_KEYBOARD_LL, CaptureKeyProc, nullptr, 0);
    if (!g_capture.hook) {
        MessageBoxW(owner, L"无法启动键盘监听，快捷键录制失败。", kAppName, MB_ICONWARNING | MB_OK);
        CaptureFinish(false);
        return;
    }

    EnableWindow(owner, FALSE);
    ShowWindow(g_capture.hwnd, SW_SHOW);
    SetTimer(g_capture.hwnd, 1, 15000, nullptr);
    CaptureUpdateDisplay();
}

// ---- 设置窗口 ----

void EndRecording(bool quitting) {
    if (!g_capture.active) return;
    g_capture.owner=nullptr;
    if (quitting) CaptureFinish(false);
    else CaptureRequestCancel();
}
}
