#include "SettingsWindow.h"

#include "Config.h"
#include "ShortcutRecorder.h"
#include <shellapi.h>
#include "KeyMapper.h"
#include "resource.h"

#include <commctrl.h>
#include <windowsx.h>

#include <iterator>
#include <algorithm>

#ifdef __GNUC__
#pragma GCC diagnostic ignored "-Wcast-function-type"
#endif

namespace ms {
namespace settings {

HFONT MakeFont(int point, bool bold, UINT dpi) {
    LOGFONTW lf{};
    lf.lfHeight = -MulDiv(point, static_cast<int>(dpi), 72);
    lf.lfWeight = bold ? FW_SEMIBOLD : FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    // 避免依赖 CRT 的 _s 系列函数，直接按长度拷贝
    const wchar_t* face = L"Microsoft YaHei UI";
    size_t i = 0;
    for (; i + 1 < std::size(lf.lfFaceName) && face[i]; ++i) lf.lfFaceName[i] = face[i];
    lf.lfFaceName[i] = L'\0';
    return CreateFontIndirectW(&lf);
}

namespace {

Palette colors{};
HINSTANCE g_hInst = nullptr;
HWND g_hwnd = nullptr;
HFONT g_font = nullptr;
HFONT g_fontBold = nullptr;
HFONT g_fontSmall = nullptr;
HBRUSH g_bgBrush = nullptr;
UINT g_dpi = 96;
HWND g_hotButton = nullptr;

LRESULT CALLBACK ButtonHover(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR) {
    if(msg==WM_MOUSEMOVE && g_hotButton!=hwnd && IsWindowEnabled(hwnd)) {
        TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,hwnd,0};
        if(TrackMouseEvent(&track)) {
            if(g_hotButton) InvalidateRect(g_hotButton,nullptr,FALSE);
            g_hotButton=hwnd;
            InvalidateRect(hwnd,nullptr,FALSE);
        }
    } else if(msg==WM_MOUSELEAVE || msg==WM_ENABLE || msg==WM_NCDESTROY) {
        if(g_hotButton==hwnd) {
            g_hotButton=nullptr;
            InvalidateRect(hwnd,nullptr,FALSE);
        }
        if(msg==WM_NCDESTROY) RemoveWindowSubclass(hwnd,ButtonHover,id);
    }
    return DefSubclassProc(hwnd,msg,wp,lp);
}

void CreateFonts(UINT dpi) {
    if (g_font) DeleteObject(g_font);
    if (g_fontBold) DeleteObject(g_fontBold);
    if (g_fontSmall) DeleteObject(g_fontSmall);
    g_font = MakeFont(10, false, dpi);
    g_fontBold = MakeFont(12, true, dpi);
    g_fontSmall = MakeFont(9, false, dpi);
}

void ApplyFonts() {
    for (const auto& item : kLayout) {
        HWND h = GetDlgItem(g_hwnd, item.id);
        if (!h) continue;
        HFONT font = g_font;
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
}

// 96 DPI 逻辑坐标 -> 当前 DPI 物理像素
int Sx(int value) {
    return MulDiv(value, static_cast<int>(g_dpi), 96);
}

void Relayout() {
    for (const auto& item : kLayout) {
        MoveWindow(GetDlgItem(g_hwnd,item.id),Sx(item.x),Sx(item.y),Sx(item.w),Sx(item.h),TRUE);
    }
}

void UpdateTheme(HWND hwnd) {
    colors=SystemPalette();
    if (g_bgBrush) DeleteObject(g_bgBrush);
    g_bgBrush=CreateSolidBrush(colors.bg);
    SetRecorderStyle(g_hInst,g_dpi,colors,g_bgBrush);
    ThemeCaption(hwnd);
    RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
}

void ResizeWindowForDpi() {
    const double scale = static_cast<double>(g_dpi) / 96.0;
    RECT rect{0, 0, static_cast<LONG>(kClientW * scale), static_cast<LONG>(kClientH * scale)};
    const DWORD style = static_cast<DWORD>(GetWindowLongPtrW(g_hwnd, GWL_STYLE));
    const DWORD exStyle = static_cast<DWORD>(GetWindowLongPtrW(g_hwnd, GWL_EXSTYLE));

    using AdjustFn = BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT);
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    auto adjust = reinterpret_cast<AdjustFn>(GetProcAddress(user32, "AdjustWindowRectExForDpi"));
    if (adjust) {
        adjust(&rect, style, FALSE, exStyle, g_dpi);
    } else {
        AdjustWindowRectEx(&rect, style, FALSE, exStyle);
    }
    SetWindowPos(g_hwnd, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

// ---- 组合框 ----
constexpr int kIndexCustom = 8;
constexpr int kIndexOriginal = 9;
constexpr int kIndexDisabled = 10;

int ComboIndexForMapping(const Mapping& m) {
    switch (m.kind) {
        case ActionKind::Preset: {
            int index = 0;
            for (const PresetDef* p = PresetTable(); p && p->label; ++p, ++index) {
                if (p->id == m.preset) return index;
            }
            return 0;
        }
        case ActionKind::Custom:   return kIndexCustom;
        case ActionKind::Original: return kIndexOriginal;
        case ActionKind::Disabled: break;
    }
    return kIndexDisabled;
}

std::wstring HotkeyDisplayText(const Mapping& m) {
    switch (m.kind) {
        case ActionKind::Preset:   return keymap::HotkeyText(PresetHotkey(m.preset));
        case ActionKind::Custom:   return keymap::HotkeyText(m.hotkey);
        case ActionKind::Original: return L"（不拦截侧键）";
        case ActionKind::Disabled: break;
    }
    return L"（无动作）";
}

const wchar_t* ActionName(const Mapping& m) {
    switch(m.kind) {
        case ActionKind::Preset: return keymap::PresetDisplayName(m.preset);
        case ActionKind::Original: return L"原始功能";
        case ActionKind::Disabled: return L"禁用";
        default: return L"自定义";
    }
}

void CreateControls() {
    const auto create = [](const wchar_t* className, const wchar_t* text, int id, DWORD style) {
        return CreateWindowW(className, text, WS_CHILD | WS_VISIBLE | style,
                             0, 0, 0, 0, g_hwnd, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)),
                             g_hInst, nullptr);
    };

    for(const auto& item:kLayout) {
        if(const auto button=create(L"BUTTON",item.name,item.id,BS_OWNERDRAW|WS_TABSTOP))
            SetWindowSubclass(button,ButtonHover,1,0);
    }
}

Mapping& MappingForButton(int comboId) {
    AppConfig& cfg = GetConfig();
    return (comboId == kIdCombo4) ? cfg.button4 : cfg.button5;
}

void SelectAction(int comboId) {
    auto menu=CreatePopupMenu();
    if (!menu) return;
    UINT cmd=1;
    for (const auto* p=PresetTable();p->label;++p)
        AppendMenuW(menu,MF_STRING,cmd++,keymap::PresetDisplayFull(p->id).c_str());
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,kIndexCustom+1,L"自定义快捷键…");
    AppendMenuW(menu,MF_STRING,kIndexOriginal+1,L"保留鼠标原始功能");
    AppendMenuW(menu,MF_STRING,kIndexDisabled+1,L"禁用此侧键");
    CheckMenuItem(menu,ComboIndexForMapping(MappingForButton(comboId))+1,MF_BYCOMMAND|MF_CHECKED);
    RECT r{};
    GetWindowRect(GetDlgItem(g_hwnd,comboId),&r);
    int index=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,r.left,r.bottom,0,g_hwnd,nullptr)-1;
    DestroyMenu(menu);
    if(index<0 || !g_hwnd) return;

    if (index == kIndexCustom) {
        CaptureStart(g_hwnd, comboId);
        return;
    }

    Mapping& target = MappingForButton(comboId);
    if (index == kIndexOriginal) {
        target = Mapping{ActionKind::Original, PresetAction::Copy, {}};
    } else if (index == kIndexDisabled) {
        target = Mapping{ActionKind::Disabled, PresetAction::Copy, {}};
    } else {
        int i = 0;
        for (const PresetDef* p = PresetTable(); p && p->label; ++p, ++i) {
            if (i == index) {
                target = Mapping{ActionKind::Preset, p->id, {}};
                break;
            }
        }
    }
    ApplyConfig();
}

void OnCaptureResult(WPARAM ok, LPARAM lp) {
    const auto* result = reinterpret_cast<const CaptureResult*>(lp);
    if (ok && result && (result->targetCombo == kIdCombo4 || result->targetCombo == kIdCombo5) &&
        IsShortcutMainKey(result->hotkey.vk)) {
        Mapping& target = MappingForButton(result->targetCombo);
        target = Mapping{ActionKind::Custom, PresetAction::Copy, result->hotkey};
        ApplyConfig();
    } else {
        RefreshFromConfig();  // 取消：回到录制前的配置显示
    }
}

LRESULT CALLBACK SettingsProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            g_hwnd = hwnd;
            g_dpi = 96;
            {
                using DpiFn = UINT(WINAPI*)(HWND);
                HMODULE user32 = GetModuleHandleW(L"user32.dll");
                auto dpiFn = reinterpret_cast<DpiFn>(GetProcAddress(user32, "GetDpiForWindow"));
                if (dpiFn) g_dpi = dpiFn(hwnd);
            }
            UpdateTheme(hwnd);
            CreateControls();
            CreateFonts(g_dpi);
            ApplyFonts();
            ResizeWindowForDpi();
            Relayout();
            RefreshFromConfig();
            return 0;

        case WM_THEMECHANGED:
        case WM_SETTINGCHANGE:
            UpdateTheme(hwnd);
            return 0;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC dc=BeginPaint(hwnd,&ps);
            Canvas{dc,g_dpi,colors,g_font,g_fontBold,g_fontSmall}.page(
                HotkeyDisplayText(GetConfig().button4),HotkeyDisplayText(GetConfig().button5));
            EndPaint(hwnd,&ps);
            return 0;
        }
        case WM_DRAWITEM: {
            auto& item=*reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
            if(item.CtlType!=ODT_BUTTON) break;
            Canvas{item.hDC,g_dpi,colors,g_font,g_fontBold,g_fontSmall}.button(item,g_hotButton==item.hwndItem);
            return TRUE;
        }
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            const int code = HIWORD(wp);
            if (code == BN_CLICKED) {
                if (id==kIdCombo4 || id==kIdCombo5) SelectAction(id);
                else if (id==kIdDone || id==IDCANCEL) DestroyWindow(hwnd);
                else if (id==kIdGitHub)
                    ShellExecuteW(hwnd,L"open",L"https://github.com/duanap/MouseSide",nullptr,nullptr,SW_SHOWNORMAL);
                else if (id == kIdBtn4Record) CaptureStart(hwnd, kIdCombo4);
                else if (id == kIdBtn5Record) CaptureStart(hwnd, kIdCombo5);
                else if (id == kIdChkEnable) {
                    SetMappingEnabled(!MappingActive());
                } else if (id == kIdChkAutoStart) {
                    AppConfig& cfg = GetConfig();
                    const bool want = !cfg.autoStart;
                    if (config::SetAutoStart(want)) {
                        cfg.autoStart = want;
                        ApplyConfig();
                    } else {
                        MessageBoxW(hwnd, L"修改开机自动启动失败，可能是注册表权限不足。",
                                    kAppName, MB_ICONWARNING | MB_OK);
                    }
                    RefreshFromConfig();
                } else if (id == kIdBtnReset) {
                    AppConfig& cfg = GetConfig();
                    if (MessageBoxW(hwnd,L"恢复默认侧键映射并启用？开机启动设置将保留。",
                                    kAppName,MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES) return 0;
                    const bool autoStart = cfg.autoStart;
                    config::ResetToDefault(cfg);
                    cfg.autoStart = autoStart;
                    SetMappingEnabled(true);
                } else if (id == kIdBtnExit) {
                    PostMessageW(GetWindow(hwnd, GW_OWNER), WM_COMMAND, kMenuExit, 0);
                }
                return 0;
            }
            break;
        }
        case WM_MS_STATE_CHANGED:
            RefreshFromConfig();
            return 0;
        case WM_MS_CAPTURE_RESULT:
            OnCaptureResult(wp, lp);
            return 0;
        case WM_DPICHANGED: {
            g_dpi = static_cast<UINT>(HIWORD(wp));
            SetRecorderStyle(g_hInst,g_dpi,colors,g_bgBrush);
            if (const auto* rect = reinterpret_cast<const RECT*>(lp)) {
                SetWindowPos(hwnd, nullptr, rect->left, rect->top,
                             rect->right - rect->left, rect->bottom - rect->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
            }
            CreateFonts(g_dpi);
            ApplyFonts();
            Relayout();
            InvalidateRect(hwnd, nullptr, TRUE);
            return 0;
        }
        case WM_DESTROY:
            EndRecording(false);
            g_hwnd = nullptr;
            if (g_font) { DeleteObject(g_font); g_font = nullptr; }
            if (g_fontBold) { DeleteObject(g_fontBold); g_fontBold = nullptr; }
            if (g_fontSmall) { DeleteObject(g_fontSmall); g_fontSmall = nullptr; }
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

bool Register(HINSTANCE hInst) {
    g_hInst = hInst;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = SettingsProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = kSettingsClass;
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP));
    wc.hIconSm = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP));
    if (!RegisterClassExW(&wc)) return false;

    WNDCLASSEXW cap{};
    cap.cbSize = sizeof(cap);
    cap.lpfnWndProc = CaptureProc;
    cap.hInstance = hInst;
    cap.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    cap.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    cap.lpszClassName = kCaptureClass;
    cap.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP));
    cap.cbWndExtra = sizeof(LONG_PTR);  // 存放录制窗口的大号字体句柄
    if (!RegisterClassExW(&cap)) return false;

    return true;
}

void Show(HWND owner) {
    if (g_hwnd) {
        if (IsIconic(g_hwnd)) ShowWindow(g_hwnd, SW_RESTORE);
        SetForegroundWindow(g_hwnd);
        return;
    }

    const HWND hwnd = CreateWindowExW(0, kSettingsClass, (std::wstring(kAppName)+L"  "+kVersionText).c_str(),
                                      WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN,
                                      CW_USEDEFAULT, CW_USEDEFAULT, kClientW, kClientH,
                                      owner, nullptr, g_hInst, nullptr);
    if (!hwnd) return;

    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
}

void RefreshFromConfig() {
    if (!g_hwnd) return;
    const AppConfig& cfg = GetConfig();

    SetDlgItemTextW(g_hwnd,kIdCombo4,ActionName(cfg.button4));
    SetDlgItemTextW(g_hwnd,kIdCombo5,ActionName(cfg.button5));
    for (int id:{kIdCombo4,kIdCombo5,kIdBtn4Record,kIdBtn5Record})
        EnableWindow(GetDlgItem(g_hwnd,id),MappingActive());
    RedrawWindow(g_hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
}

bool Navigate(MSG& msg) {
    return g_hwnd && msg.message>=WM_KEYFIRST && msg.message<=WM_KEYLAST &&
           (msg.hwnd==g_hwnd || IsChild(g_hwnd,msg.hwnd)) && IsDialogMessageW(g_hwnd,&msg);
}

void CloseAll() {
    EndRecording(true);
    if (g_hwnd) DestroyWindow(g_hwnd);
    if (g_bgBrush) { DeleteObject(g_bgBrush); g_bgBrush = nullptr; }
}

}  // namespace settings
}  // namespace ms
