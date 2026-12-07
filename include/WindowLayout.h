#pragma once
#include "GameVector.h"
#include <algorithm>
#include <optional>

struct WindowLayout {
    static constexpr int width=1280,height=720;
    int x=0,y=0,w=0,h=0;

    static WindowLayout fit(int width,int height) {
        const int units=std::min(width/16,height/9);
        return {(width-units*16)/2,(height-units*9)/2,units*16,units*9};
    }
    float scale() const { return float(w)/width; }
    std::optional<Vec> aim(int px,int py) const {
        if (w<=0 || px<x || py<y || px>=x+w || py>=y+h) return std::nullopt;
        return Vec{(px-x)/scale(),(py-y)/scale()};
    }
};
