// Runs only beside the native Windows player. Keep this small helper alive
// across a crash so the shortcut can be restored even without a game frame.
#include "shortcut.hpp"
#include "controls_data.hpp"
#include <windows.h>
#include <cwchar>
#include <cstdlib>

namespace {
bool active(DWORD game) {
    const HWND window=GetForegroundWindow();
    DWORD owner{};
    if(!window||!GetWindowThreadProcessId(window,&owner)||owner!=game||IsIconic(window))return false;
    if(GetWindowLongPtrW(window,GWL_STYLE)&WS_CAPTION)return false;
    MONITORINFO screen{};
    screen.cbSize=sizeof screen;
    RECT bounds{};
    return GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&screen)&&
           GetWindowRect(window,&bounds)&&EqualRect(&screen.rcMonitor,&bounds);
}
bool apply(platform::Shortcut& guard,bool full) {
    STICKYKEYS state{};
    state.cbSize=sizeof state;
    if(!SystemParametersInfoW(SPI_GETSTICKYKEYS,sizeof state,&state,0))return false;
    return guard.update(full,(state.dwFlags&SKF_STICKYKEYSON)!=0,state.dwFlags,[&](std::uint32_t flags) {
        state.dwFlags=flags;
        return SystemParametersInfoW(SPI_SETSTICKYKEYS,sizeof state,&state,0)!=FALSE;
    });
}
} // namespace

int WINAPI wWinMain(HINSTANCE,HINSTANCE,wchar_t* arg,int) {
    wchar_t* end{};
    const DWORD id=std::wcstoul(arg,&end,10);
    if(!id||!end||*end)return 1;
    const HANDLE game=OpenProcess(SYNCHRONIZE,FALSE,id);
    if(!game)return 1;
    platform::Shortcut guard(SKF_HOTKEYACTIVE);
    bool full=false;
    constexpr auto poll=DWORD(controls_data::shortcut_poll_ms);
    while(WaitForSingleObject(game,poll)==WAIT_TIMEOUT) {
        const bool now=active(id);
        if(now!=full&&apply(guard,now))full=now;
    }
    CloseHandle(game);
    for(unsigned i=0;i<unsigned(controls_data::restore_attempts);++i) {
        if(apply(guard,false))return 0;
        Sleep(poll);
    }
    return 1;
}
