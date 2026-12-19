#include "Drawing.h"
#include <dwmapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <initializer_list>
#include <algorithm>
#include <vector>

namespace ms::settings {
static bool Dark() {
    DWORD light=1, len=sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&len);
    return !light;
}

static Palette PaletteFor(bool dark) {
    if (dark) return {RGB(35,37,41),RGB(47,49,53),RGB(248,248,248),RGB(192,196,202),
                        RGB(69,72,77),RGB(94,199,244),RGB(17,30,40),RGB(60,64,69)};
    return {RGB(243,246,250),RGB(255,255,255),RGB(30,31,33),RGB(87,94,101),
            RGB(218,224,230),RGB(0,103,192),RGB(255,255,255),RGB(244,245,246)};
}

Palette SystemPalette() { return PaletteFor(Dark()); }

void ThemeCaption(HWND hwnd) {
    BOOL dark=Dark();
    DwmSetWindowAttribute(hwnd,20,&dark,sizeof(dark));
}


// Keep antialiasing in the Win32 paint path. GDI+ is part of Windows; no app runtime is added.
static bool VectorDrawingReady() {
    struct Runtime {
        ULONG_PTR token{};
        Runtime() {
            Gdiplus::GdiplusStartupInput input;
            Gdiplus::GdiplusStartup(&token,&input,nullptr);
        }
        ~Runtime() { if(token) Gdiplus::GdiplusShutdown(token); }
    };
    static const Runtime runtime;
    return runtime.token!=0;
}

static Gdiplus::Color VectorColor(COLORREF c) {
    return {255,GetRValue(c),GetGValue(c),GetBValue(c)};
}

static void RoundedPath(Gdiplus::GraphicsPath& path,float x,float y,float w,float h,float d) {
    d=std::min(d,std::min(w,h));
    path.AddArc(x,y,d,d,180.0f,90.0f);
    path.AddArc(x+w-d,y,d,d,270.0f,90.0f);
    path.AddArc(x+w-d,y+h-d,d,d,0.0f,90.0f);
    path.AddArc(x,y+h-d,d,d,90.0f,90.0f);
    path.CloseFigure();
}

static COLORREF Blend(COLORREF back,COLORREF fore,int weight) {
    const auto mix=[weight](int a,int b) { return (a*(100-weight)+b*weight+50)/100; };
    return RGB(mix(GetRValue(back),GetRValue(fore)),mix(GetGValue(back),GetGValue(fore)),
               mix(GetBValue(back),GetBValue(fore)));
}

enum class Glyph { Power, Reset, Exit, Github, Chevron };
static void DrawGlyph(HDC dc,RECT r,Glyph glyph,COLORREF ink) {
    if(!VectorDrawingReady()) return;
    using namespace Gdiplus;
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform(static_cast<float>(r.left),static_cast<float>(r.top));
    g.ScaleTransform(static_cast<float>(r.right-r.left)/16.0f,static_cast<float>(r.bottom-r.top)/16.0f);
    Pen pen(VectorColor(ink),1.55f);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(LineJoinRound);
    const auto lines=[&](std::initializer_list<PointF> points) {
        g.DrawLines(&pen,points.begin(),static_cast<INT>(points.size()));
    };
    switch(glyph) {
    case Glyph::Power:
        g.DrawArc(&pen,2.5f,2.5f,11.0f,11.0f,-48.0f,276.0f);
        g.DrawLine(&pen,8.0f,1.3f,8.0f,7.0f);
        break;
    case Glyph::Reset:
        g.DrawArc(&pen,2.7f,2.5f,10.8f,10.8f,220.0f,293.0f);
        lines({{2.0f,1.8f},{2.0f,5.1f},{5.2f,5.1f}});
        break;
    case Glyph::Exit:
        lines({{7.4f,2.4f},{2.3f,2.4f},{2.3f,13.6f},{7.4f,13.6f}});
        lines({{10.4f,5.0f},{13.6f,8.0f},{10.4f,11.0f}});
        g.DrawLine(&pen,6.0f,8.0f,13.5f,8.0f);
        break;
    case Glyph::Chevron:
        lines({{4.0f,6.3f},{8.0f,10.0f},{12.0f,6.3f}});
        break;
    case Glyph::Github: {
        // GitHub mark from Primer Octicons (MIT), icon blob 0e55a8ef2db1913cb35f81ae09ffdb58b5422319.
        static const PointF mark[]{
            {6.766f,11.328f},
            {4.703f,11.078f}, {3.250f,9.594f}, {3.250f,7.672f},
            {3.250f,6.891f}, {3.531f,6.047f}, {4.000f,5.484f},
            {3.797f,4.969f}, {3.828f,3.875f}, {4.063f,3.422f},
            {4.688f,3.344f}, {5.531f,3.672f}, {6.031f,4.125f},
            {6.625f,3.938f}, {7.250f,3.844f}, {8.016f,3.844f},
            {8.781f,3.844f}, {9.406f,3.938f}, {9.969f,4.109f},
            {10.453f,3.672f}, {11.313f,3.344f}, {11.938f,3.422f},
            {12.156f,3.844f}, {12.188f,4.937f}, {11.984f,5.469f},
            {12.484f,6.062f}, {12.750f,6.859f}, {12.750f,7.672f},
            {12.750f,9.594f}, {11.297f,11.047f}, {9.203f,11.312f},
            {9.734f,11.656f}, {10.093f,12.406f}, {10.093f,13.266f},
            {10.093f,13.808f}, {10.093f,14.349f}, {10.093f,14.891f},
            {10.093f,15.359f}, {10.484f,15.625f}, {10.953f,15.438f},
            {13.781f,14.359f}, {16.000f,11.530f}, {16.000f,8.030f},
            {16.000f,3.610f}, {12.406f,0.000f}, {7.984f,0.000f},
            {3.563f,0.000f}, {0.000f,3.610f}, {0.000f,8.031f},
            {-0.009f,11.347f}, {2.058f,14.314f}, {5.172f,15.453f},
            {5.594f,15.609f}, {6.000f,15.328f}, {6.000f,14.906f},
            {6.000f,14.489f}, {6.000f,14.073f}, {6.000f,13.656f},
            {5.781f,13.750f}, {5.500f,13.812f}, {5.250f,13.812f},
            {4.219f,13.812f}, {3.610f,13.250f}, {3.172f,12.203f},
            {3.000f,11.781f}, {2.812f,11.531f}, {2.453f,11.484f},
            {2.266f,11.469f}, {2.203f,11.391f}, {2.203f,11.297f},
            {2.203f,11.109f}, {2.516f,10.969f}, {2.828f,10.969f},
            {3.281f,10.969f}, {3.672f,11.250f}, {4.078f,11.829f},
            {4.391f,12.281f}, {4.718f,12.484f}, {5.109f,12.484f},
            {5.500f,12.484f}, {5.750f,12.344f}, {6.109f,11.984f},
            {6.375f,11.719f}, {6.579f,11.484f}, {6.766f,11.328f},
        };
        GraphicsPath path;
        path.AddBeziers(mark,static_cast<INT>(sizeof(mark)/sizeof(mark[0])));
        path.CloseFigure();
        SolidBrush brush(VectorColor(ink));
        g.FillPath(&brush,&path);
        break;
    }
    }
}

void Canvas::line(int x,int y,int u,int v,COLORREF c) const {
    SetDCPenColor(dc,c);
    MoveToEx(dc,px(x),px(y),nullptr);
    LineTo(dc,px(u),px(v));
}

void Canvas::tile(RECT r,COLORREF fill,COLORREF border,int radius) const {
    const int w=r.right-r.left,h=r.bottom-r.top;
    if(w<=0 || h<=0) return;
    if(radius>0 && VectorDrawingReady()) {
        using namespace Gdiplus;
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        GraphicsPath path;
        RoundedPath(path,r.left+0.5f,r.top+0.5f,static_cast<float>(w-1),
                    static_cast<float>(h-1),static_cast<float>(px(radius*2)));
        SolidBrush brush(VectorColor(fill));
        g.FillPath(&brush,&path);
        if(border!=fill) {
            Pen pen(VectorColor(border),1.0f);
            g.DrawPath(&pen,&path);
        }
        return;
    }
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
    const int w=key?18:14,h=key?32:20;
    if(!VectorDrawingReady()) {
        tile(box(x,y,w,h),p.panel,p.ink,w/2);
        return;
    }
    using namespace Gdiplus;
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform(static_cast<float>(px(x)),static_cast<float>(px(y)));
    const float scale=static_cast<float>(dpi)/96.0f;
    g.ScaleTransform(scale,scale);
    GraphicsPath body;
    RoundedPath(body,0.9f,0.9f,w-1.8f,h-1.8f,w-1.8f);
    const auto outline=MappingActive()?p.ink:p.muted;
    SolidBrush panel(VectorColor(p.panel));
    g.FillPath(&panel,&body);
    Pen pen(VectorColor(outline),1.5f);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    g.DrawPath(&pen,&body);
    const float center=w/2.0f;
    g.DrawLine(&pen,center,1.4f,center,key?12.5f:8.7f);
    g.DrawLine(&pen,3.0f,key?12.5f:8.7f,w-3.0f,key?12.5f:8.7f);
    Pen wheel(VectorColor(outline),2.25f);
    wheel.SetStartCap(LineCapRound);
    wheel.SetEndCap(LineCapRound);
    g.DrawLine(&wheel,center,key?4.6f:3.5f,center,key?8.8f:6.0f);
    if(!key) return;
    for(int i=0;i<2;++i) {
        const bool selected=key==5-i && MappingActive();
        GraphicsPath side;
        RoundedPath(side,-3.4f,7.5f+11.0f*i,5.9f,7.0f,3.5f);
        SolidBrush fill(VectorColor(selected?p.accent:p.panel));
        Pen edge(VectorColor(selected?p.accent:p.muted),1.2f);
        g.FillPath(&fill,&side);
        g.DrawPath(&edge,&side);
    }
}
void Canvas::keys(int y,const std::wstring& text) const {
    const auto color=MappingActive()?p.ink:p.muted;
    const RECT area=box(246,y-21,115,42);
    std::vector<std::wstring> parts;
    size_t start=0, split;
    int width=0;
    SelectObject(dc,smallFont);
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
            label({x,area.top,x+px(15),area.bottom},L"+",color,smallFont);
            x+=px(15);
        }
        RECT r{x,px(y-12),x+measure(parts[i]),px(y+12)};
        tile(r,Blend(p.panel,p.ink,28),Blend(p.panel,p.ink,28),4);
        r.bottom-=px(1);
        tile(r,p.keys,p.edge,4);
        label(r,parts[i],color,smallFont);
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
    label(box(16,369,198,36),L"关闭窗口后仍在托盘运行",p.muted,smallFont,DT_LEFT);
    RestoreDC(dc,saved);
}

void Canvas::button(const DRAWITEMSTRUCT& d,bool hovered) const {
    int saved=SaveDC(dc);
    BeginDrawing(dc);
    const int id=d.CtlID;
    const bool footer=id==kIdGitHub||id==kIdDone;
    const bool combo=id==kIdCombo4||id==kIdCombo5;
    const bool framed=combo||id==kIdBtn4Record||id==kIdBtn5Record;
    const bool disabled=(d.itemState&ODS_DISABLED)!=0;
    const bool pressed=!disabled&&(d.itemState&ODS_SELECTED);
    const bool hot=!disabled&&hovered;
    COLORREF ink=disabled?p.muted:p.ink;
    const COLORREF background=footer?p.bg:p.panel;
    RECT r=d.rcItem;
    wchar_t s[256]{};
    GetWindowTextW(d.hwndItem,s,256);
    tile(r,background,background,0);
    const auto insetFill=[&] {
        auto b=r;
        InflateRect(&b,-px(2),-px(2));
        const auto fill=Blend(background,p.accent,pressed?18:9);
        tile(b,fill,fill,5);
    };
    if(id==kIdChkEnable||id==kIdChkAutoStart) {
        const bool on=id==kIdChkEnable?MappingActive():GetConfig().autoStart;
        if(pressed||hot) insetFill();
        if(id==kIdChkEnable) mouse(13,8,0);
        else DrawGlyph(dc,box(12,10,16,16),Glyph::Power,ink);
        label(box(45,0,300,36),s,ink,normal,DT_LEFT);
        const auto accent=on&&(hot||pressed)?Blend(p.accent,p.ink,pressed?22:12):p.accent;
        tile(box(365,7,42,22),on?accent:p.panel,on?accent:(hot?p.ink:p.muted),11);
        const auto dot=on?p.contrast:p.muted;
        tile(box(on?388:369,11,14,14),dot,dot,7);
    } else {
        if(id==kIdDone) {
            const auto fill=disabled?p.keys:Blend(p.accent,p.ink,pressed?25:(hot?13:0));
            tile(r,fill,p.accent,6);
            ink=disabled?p.muted:p.contrast;
        } else if(framed) {
            const auto fill=disabled?p.keys:Blend(p.panel,p.accent,pressed?18:(hot?8:0));
            tile(r,fill,hot||pressed?p.accent:p.edge,5);
        } else if(pressed||hot) insetFill();
        UINT align=DT_CENTER;
        if(combo) {
            r.left+=px(12);
            r.right-=px(22);
            DrawGlyph(dc,box(82,7,16,16),Glyph::Chevron,ink);
            align=DT_LEFT;
        }
        if(id==kIdBtnReset||id==kIdBtnExit||id==kIdGitHub) {
            const auto glyph=id==kIdBtnReset?Glyph::Reset:id==kIdBtnExit?Glyph::Exit:Glyph::Github;
            DrawGlyph(dc,box(15,9,16,16),glyph,ink);
            r.left+=px(40);
            align=DT_LEFT;
        }
        label(r,s,ink,normal,align);
    }
    if(d.itemState&ODS_FOCUS) {
        RECT focus=d.rcItem;
        InflateRect(&focus,-px(3),-px(3));
        DrawFocusRect(dc,&focus);
    }
    RestoreDC(dc,saved);
}
}
