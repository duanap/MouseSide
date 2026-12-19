#pragma once
#include "Drawing.h"
namespace ms::settings {
struct CaptureResult {
    int targetCombo;
    Hotkey hotkey;
};

HFONT MakeFont(int point, bool bold, UINT dpi);
void SetRecorderStyle(HINSTANCE instance, UINT dpi, Palette palette, HBRUSH background);
LRESULT CALLBACK CaptureProc(HWND, UINT, WPARAM, LPARAM);
void CaptureStart(HWND owner, int targetCombo);
void EndRecording(bool quitting);
}
