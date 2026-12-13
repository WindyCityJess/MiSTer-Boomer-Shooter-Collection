#pragma once
// ExplorerMonitors for Linux (the MiSTer hybrid build): one screen, the core's video mode. MiSTer port,
// WindyCityJess 2026-12-12.
#include <windows.h>
#include <string>
#include <vector>
struct ExplorerMonitor {std::string id;std::wstring label;RECT area{},work{};bool primary=false;unsigned dpi=96;std::wstring device;};
inline std::vector<ExplorerMonitor> explorerMonitors(){ExplorerMonitor m;m.id="mister";m.label=L"MiSTer";m.primary=true;
    m.area=RECT{0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};m.work=m.area;m.device=L"MiSTer";return {m};}
inline unsigned explorerMonitorIndex(const std::vector<ExplorerMonitor>& monitors,const std::string& id){
    for(unsigned i=0;i<monitors.size();++i)if(monitors[i].id==id)return i;return 0;}
inline RECT explorerWindowBounds(const ExplorerMonitor& monitor,int,int,bool){return monitor.area;}
inline void explorerEnablePerMonitorDpi(){}
