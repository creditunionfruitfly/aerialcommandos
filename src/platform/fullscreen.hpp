#pragma once
#ifdef _WIN32
#include <windows.h>
// The SDK still defines these segmented pointer qualifiers as empty macros.
// Both the camera director and the photo controls use them as names.
#undef near
#undef far
#include <filesystem>
#include <string>

namespace platform {
// Reuse the starter's HWND. The companion owns the temporary shortcut
// adjustment and monitors both foreground status and process lifetime.
class Fullscreen {
    HANDLE helper{};
    WINDOWPLACEMENT before{};
    LONG_PTR style{};
    bool active{};
    void startHelper(const std::filesystem::path& base) {
        if(helper)return;
        const auto program=base/L"flight-shortcuts.exe";
        auto command=L"\""+program.wstring()+L"\" "+std::to_wstring(GetCurrentProcessId());
        STARTUPINFOW start{};
        start.cb=sizeof start;
        PROCESS_INFORMATION child{};
        if(CreateProcessW(program.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&start,&child)) {
            CloseHandle(child.hThread);
            helper=child.hProcess;
        }
    }
  public:
    Fullscreen()=default;
    Fullscreen(const Fullscreen&)=delete;
    Fullscreen& operator=(const Fullscreen&)=delete;
    ~Fullscreen(){if(helper)CloseHandle(helper);}
    void toggle(void* handle,const std::filesystem::path& base) {
        const auto hwnd=static_cast<HWND>(handle);
        if(!hwnd)return;
        if(active) {
            SetWindowLongPtrW(hwnd,GWL_STYLE,style);
            SetWindowPlacement(hwnd,&before);
            SetWindowPos(hwnd,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);
            active=false;
            return;
        }
        MONITORINFO monitor{};
        monitor.cbSize=sizeof monitor;
        before.length=sizeof before;
        if(!GetWindowPlacement(hwnd,&before)||!GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&monitor))return;
        style=GetWindowLongPtrW(hwnd,GWL_STYLE);
        const auto& r=monitor.rcMonitor;
        startHelper(base);
        SetWindowLongPtrW(hwnd,GWL_STYLE,style&~LONG_PTR(WS_OVERLAPPEDWINDOW));
        SetWindowPos(hwnd,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
        active=true;
    }
};
} // namespace platform
#endif
