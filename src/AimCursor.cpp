#include "AimCursor.h"
#include "RenderPrimitives.h"
#include <cmath>
#include <memory>
#include <ostream>

namespace {
ALLEGRO_MOUSE_CURSOR* makeNativeCursor(bool ringOnly) {
    ALLEGRO_STATE saved;
    al_store_state(&saved,ALLEGRO_STATE_NEW_BITMAP_PARAMETERS | ALLEGRO_STATE_TARGET_BITMAP);
    al_set_new_bitmap_flags(ALLEGRO_MEMORY_BITMAP);
    constexpr int size=37,center=size/2;
    const std::unique_ptr<ALLEGRO_BITMAP,decltype(&al_destroy_bitmap)> bitmap(
        al_create_bitmap(size,size),al_destroy_bitmap);
    al_restore_state(&saved);
    if (!bitmap) return nullptr;

    al_set_target_bitmap(bitmap.get());
    al_clear_to_color(al_map_rgba(0,0,0,0));
    const auto gold=al_map_rgb(245,217,174),border=al_map_rgb(55,32,19);
    for (int y=0;y<size;++y) for (int x=0;x<size;++x) {
        const int dx=std::abs(x-center),dy=std::abs(y-center);
        const float circle=std::abs(std::hypot(float(dx),float(dy))-12.f);
        const bool outerCross=!ringOnly && ((dx<=1 && dy<=17) || (dy<=1 && dx<=17));
        const bool innerCross=!ringOnly && ((dx==0 && dy<=16) || (dy==0 && dx<=16));
        if (circle<=1.7f || outerCross)
            al_put_pixel(x,y,circle<=.85f || innerCross ? gold : border);
    }
    al_restore_state(&saved);
    return al_create_mouse_cursor(bitmap.get(),center,center);
}
}

AimCursor::AimCursor(ALLEGRO_DISPLAY* display,bool software,std::ostream* diagnostics)
    : display(display),diagnostics(diagnostics) {
    if (!software) {
        crosshair=makeNativeCursor(false);
        ring=makeNativeCursor(true);
    }
    if (diagnostics) *diagnostics<<"Input cursor: native_crosshair="<<bool(crosshair)
                                 <<" native_ring="<<bool(ring)<<" forced_software="<<software<<'\n';
}

AimCursor::~AimCursor() {
    select(Shape::Arrow);
    if (ring) al_destroy_mouse_cursor(ring);
    if (crosshair) al_destroy_mouse_cursor(crosshair);
}

void AimCursor::select(Shape requested) {
    if (shape==requested) return;
    shape=requested;
    if (shape==Shape::Arrow) {
        al_set_system_mouse_cursor(display,ALLEGRO_SYSTEM_MOUSE_CURSOR_ARROW);
        if (hidden && al_show_mouse_cursor(display)) hidden=false;
        nativeSelected=false;
        return;
    }
    auto* cursor=shape==Shape::Ring ? ring : crosshair;
    nativeSelected=cursor && al_set_mouse_cursor(display,cursor);
    if (nativeSelected && hidden && al_show_mouse_cursor(display)) hidden=false;
    if (!nativeSelected && !hidden) hidden=al_hide_mouse_cursor(display);
    if (diagnostics) *diagnostics<<"Input cursor mode: "
                                 <<(nativeSelected && !hidden ? "native" : hidden ? "software" : "system fallback")<<'\n';
}

void AimCursor::draw(Vec p) const {
    // 只有系統游標已隱藏時才繪製準星，避免同時出現兩個游標。
    if (shape==Shape::Arrow || !hidden) return;
    const auto cream=al_map_rgb(245,217,174);
    renderPrimitives::circle(p.x,p.y,12,cream,shape==Shape::Ring ? 2.f : 1.f);
    if (shape==Shape::Ring) return;
    renderPrimitives::line(p.x-17,p.y,p.x+17,p.y,cream,1);
    renderPrimitives::line(p.x,p.y-17,p.x,p.y+17,cream,1);
}
