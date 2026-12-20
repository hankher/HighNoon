#pragma once
#include <allegro5/allegro.h>

struct WindowMetrics {
    int width=0,height=0;
    float backingScale=1.f;
};
WindowMetrics usableScreen();
WindowMetrics windowMetrics(ALLEGRO_DISPLAY* display);
