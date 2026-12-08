#pragma once

#include "GameVector.h"
#include <allegro5/allegro.h>
#include <iosfwd>

class AimCursor {
public:
    enum class Shape { Arrow, Crosshair, Ring };
    AimCursor(ALLEGRO_DISPLAY* display,bool software,std::ostream* diagnostics);
    ~AimCursor();
    AimCursor(const AimCursor&)=delete;
    AimCursor& operator=(const AimCursor&)=delete;
    void select(Shape requested);
    void draw(Vec position) const;

private:
    ALLEGRO_DISPLAY* display;
    ALLEGRO_MOUSE_CURSOR* crosshair=nullptr;
    ALLEGRO_MOUSE_CURSOR* ring=nullptr;
    std::ostream* diagnostics;
    Shape shape=Shape::Arrow;
    bool nativeSelected=false,hidden=false;
};
