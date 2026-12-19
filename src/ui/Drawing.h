#pragma once
#include "Layout.h"

namespace ms::settings {
struct Palette {
    COLORREF bg, panel, ink, muted, edge, accent, contrast, keys;
};
Palette SystemPalette();
void ThemeCaption(HWND hwnd);
struct Canvas {
    HDC dc;
    UINT dpi;
    Palette p;
    HFONT normal, heading, smallFont;
    int px(int n) const { return MulDiv(n, dpi, 96); }
    RECT box(int x,int y,int w,int h) const { return {px(x),px(y),px(x+w),px(y+h)}; }
    void line(int x,int y,int u,int v,COLORREF color) const;
    void tile(RECT r,COLORREF fill,COLORREF border,int radius) const;
    void label(RECT r,const std::wstring& s,COLORREF ink,HFONT font,UINT align=DT_CENTER) const;
    void mouse(int x,int y,int key) const;
    void keys(int y,const std::wstring& text) const;
    void page(const std::wstring& four,const std::wstring& five) const;
    void button(const DRAWITEMSTRUCT& item,bool hovered) const;
};
}
