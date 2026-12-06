#pragma once

#include "GameVector.h"

struct ContinueButton {
    static constexpr float left=535, right=745, top=548, bottom=598;
    static bool contains(Vec p) { return p.x>=left && p.x<=right && p.y>=top && p.y<=bottom; }
};
struct PauseMenu {
    enum Action { Resume, Restart, MainMenu, Count };
    static constexpr float left=454, right=826, top=324, spacing=62, height=48;
    static int hit(Vec p) {
        if (p.x<left || p.x>right || p.y<top) return -1;
        const int row=int((p.y-top)/spacing);
        return row<Count && p.y<=top+row*spacing+height ? row : -1;
    }
};
