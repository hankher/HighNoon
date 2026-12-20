#ifndef __APPLE__
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "WindowMetrics.h"
#include <allegro5/allegro_windows.h>

WindowMetrics usableScreen() {
    MONITORINFO info{};
    info.cbSize=sizeof(info);
    const HMONITOR monitor=MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY);
    if (!GetMonitorInfoW(monitor,&info)) return {};
    return {int(info.rcWork.right-info.rcWork.left),int(info.rcWork.bottom-info.rcWork.top),1.f};
}

WindowMetrics windowMetrics(ALLEGRO_DISPLAY* display) {
    RECT client{};
    const auto window=al_get_win_window_handle(display);
    if (!GetClientRect(window,&client))
        return {al_get_display_width(display),al_get_display_height(display),1.f};
    const auto dpi=GetDpiForWindow(window);
    return {int(client.right-client.left),int(client.bottom-client.top),dpi ? dpi/96.f : 1.f};
}
#endif
