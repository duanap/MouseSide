#include "Drawing.h"
#include <dwmapi.h>
#include <algorithm>
#include <vector>

namespace ms::settings {
static bool Dark() {
    DWORD light=1, len=sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&len);
    return !light;
}

Palette SystemPalette() {
    if (Dark()) return {RGB(35,37,41),RGB(47,49,53),RGB(248,248,248),RGB(192,196,202),
                        RGB(69,72,77),RGB(94,199,244),RGB(17,30,40),RGB(60,64,69)};
    return {RGB(243,246,250),RGB(255,255,255),RGB(30,31,33),RGB(87,94,101),
            RGB(218,224,230),RGB(0,103,192),RGB(255,255,255),RGB(244,245,246)};
}

void ThemeCaption(HWND hwnd) {
    BOOL dark=Dark();
    DwmSetWindowAttribute(hwnd,20,&dark,sizeof(dark));
}

void Canvas::line(int x,int y,int u,int v,COLORREF c) const {
    SetDCPenColor(dc,c);
    MoveToEx(dc,px(x),px(y),nullptr);
    LineTo(dc,px(u),px(v));
}

void Canvas::tile(RECT r,COLORREF fill,COLORREF border,int radius) const {
    SetDCBrushColor(dc,fill);
    SetDCPenColor(dc,border);
    RoundRect(dc,r.left,r.top,r.right,r.bottom,px(radius*2),px(radius*2));
}

void Canvas::label(RECT r,const std::wstring& s,COLORREF ink,HFONT font,UINT align) const {
    SelectObject(dc,font);
    SetTextColor(dc,ink);
    DrawTextW(dc,s.c_str(),-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS|align);
}

void Canvas::mouse(int x,int y,int key) const {
    const int w=key?19:14, h=key?32:20;
    tile(box(x,y,w,h),p.panel,p.ink,w/2);
    line(x+w/2,y+1,x+w/2,y+6,p.ink);
    tile(box(x+w/2-1,y+4,3,6),p.ink,p.ink,1);
    if (!key) return;
    for(int i=0;i<2;i++) {
        auto color=(key==5-i && MappingActive())?p.accent:p.muted;
        tile(box(x-4,y+7+10*i,6,9),color,color,2);
    }
}

void Canvas::keys(int y,const std::wstring& text) const {
    const auto color=MappingActive()?p.ink:p.muted;
    const RECT area=box(246,y-21,115,42);
    std::vector<std::wstring> parts;
    size_t start=0, split;
    int width=0;
    SelectObject(dc,small);
    auto measure=[&](const std::wstring& s) {
        SIZE size{};
        GetTextExtentPoint32W(dc,s.c_str(),static_cast<int>(s.size()),&size);
        return size.cx+px(14);
    };
    do {
        split=text.find(L" + ",start);
        parts.push_back(text.substr(start,split-start));
        width+=measure(parts.back());
        if(split!=std::wstring::npos) { width+=px(15); start=split+3; }
    } while(split!=std::wstring::npos);
    if(text.empty()) return;
    if(width>area.right-area.left || text.front()==L'（') {
        SetTextColor(dc,color);
        RECT r=area;
        RECT bounds=area;
        DrawTextW(dc,text.c_str(),-1,&bounds,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);
        r.top+=std::max<LONG>(0,(area.bottom-area.top-bounds.bottom+bounds.top)/2);
        DrawTextW(dc,text.c_str(),-1,&r,DT_CENTER|DT_WORDBREAK|DT_NOPREFIX|DT_END_ELLIPSIS);
        return;
    }
    LONG x=(area.left+area.right-width)/2;
    for(size_t i=0;i<parts.size();++i) {
        if(i) {
            label({x,area.top,x+px(15),area.bottom},L"+",color,small);
            x+=px(15);
        }
        RECT r{x,px(y-12),x+measure(parts[i]),px(y+12)};
        tile(r,p.muted,p.muted,4);
        r.bottom-=px(2);
        tile(r,p.keys,p.edge,4);
        label(r,parts[i],color,small);
        x=r.right;
    }
}

static void BeginDrawing(HDC dc) {
    SelectObject(dc,GetStockObject(DC_PEN));
    SelectObject(dc,GetStockObject(DC_BRUSH));
    SetBkMode(dc,TRANSPARENT);
}

void Canvas::page(const std::wstring& four,const std::wstring& five) const {
    int saved=SaveDC(dc);
    BeginDrawing(dc);
    tile(box(-1,-1,kClientW+2,kClientH+2),p.bg,p.bg,0);
    label(box(19,9,200,34),L"侧键映射",p.ink,heading,DT_LEFT);
    label(box(19,205,200,34),L"常规",p.ink,heading,DT_LEFT);
    tile(box(16,52,424,148),p.panel,p.edge,8);
    tile(box(16,251,424,98),p.panel,p.edge,8);
    for(int y:{101,150,300,361}) line(17,y,439,y,p.edge);
    for(int key:{4,5}) {
        int y=key==4?126:174;
        mouse(36,y-16,key);
        label(box(65,y-16,73,32),key==4?L"侧键 4":L"侧键 5",
              MappingActive()?p.ink:p.muted,normal,DT_LEFT);
        keys(y,key==4?four:five);
    }
    label(box(16,369,198,36),L"关闭窗口后仍在托盘运行",p.muted,small,DT_LEFT);
    RestoreDC(dc,saved);
}

void Canvas::button(const DRAWITEMSTRUCT& d) const {
    int saved=SaveDC(dc);
    BeginDrawing(dc);
    const int id=d.CtlID;
    bool footer=id==kIdGitHub||id==kIdDone;
    bool combo=id==kIdCombo4||id==kIdCombo5;
    bool framed=combo||id==kIdBtn4Record||id==kIdBtn5Record;
    bool pressed=d.itemState&ODS_SELECTED;
    COLORREF ink=(d.itemState&ODS_DISABLED)?p.muted:p.ink;
    RECT r=d.rcItem;
    wchar_t s[256]{};
    GetWindowTextW(d.hwndItem,s,256);
    tile(r,footer?p.bg:p.panel,footer?p.bg:p.panel,0);
    if(id==kIdChkEnable||id==kIdChkAutoStart) {
        bool on=id==kIdChkEnable?MappingActive():GetConfig().autoStart;
        if(id==kIdChkEnable) mouse(13,8,0);
        else {
            tile(box(12,10,16,16),p.panel,ink,8);
            tile(box(17,9,6,5),p.panel,p.panel,0);
            line(20,8,20,17,ink);
        }
        label(box(45,0,300,36),s,ink,normal,DT_LEFT);
        tile(box(365,7,42,22),on?p.accent:p.panel,on?p.accent:p.muted,11);
        auto dot=on?p.contrast:p.muted;
        tile(box(on?388:369,11,14,14),dot,dot,7);
    } else {
        if(id==kIdDone) {
            tile(r,pressed?p.muted:p.accent,p.accent,6);
            ink=p.contrast;
        } else if(framed||pressed) tile(r,pressed?p.keys:p.panel,p.muted,5);
        if(combo) {
            r.right-=px(21);
            line(84,13,89,18,ink);
            line(89,18,94,13,ink);
        }
        if(id==kIdBtnReset||id==kIdBtnExit||id==kIdGitHub) {
            const auto glyph=id==kIdBtnReset?L"↶":id==kIdBtnExit?L"⇥":L"↗";
            label(box(4,0,24,34),glyph,ink,heading);
            r.left+=px(22);
        }
        label(r,s,ink,normal);
    }
    if(d.itemState&ODS_FOCUS) {
        RECT focus=d.rcItem;
        InflateRect(&focus,-px(3),-px(3));
        DrawFocusRect(dc,&focus);
    }
    RestoreDC(dc,saved);
}
}
