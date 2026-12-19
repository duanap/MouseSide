#pragma once
#include "Common.h"

namespace ms::settings {
enum CtrlId : int {
    kIdCombo4 = 200, kIdBtn4Record, kIdCombo5, kIdBtn5Record,
    kIdChkEnable, kIdChkAutoStart, kIdBtnReset, kIdBtnExit, kIdGitHub, kIdDone
};

struct LayoutItem {
    int id, x, y, w, h;
    const wchar_t* name;
};

constexpr int kClientW = 456, kClientH = 420;
constexpr LayoutItem kLayout[] = {
    {kIdChkEnable,   20,  59,416,36,L"启用侧键映射"},
    {kIdCombo4,    140, 111,102,30,L"侧键 4"},
    {kIdBtn4Record,365, 111, 62,30,L"录制"},
    {kIdCombo5,    140, 159,102,30,L"侧键 5"},
    {kIdBtn5Record,365, 159, 62,30,L"录制"},
    {kIdChkAutoStart,20,258,416,36,L"开机自动启动"},
    {kIdBtnReset,   25, 307,152,34,L"恢复默认配置"},
    {kIdBtnExit,   306, 307,125,34,L"退出程序"},
    {kIdGitHub,    216, 370, 92,34,L"GitHub"},
    {kIdDone,      329, 369,111,36,L"完成"},
};
}
