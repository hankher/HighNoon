#pragma once

#include "GameVector.h"
#include <algorithm>
#include <array>

struct PoseWarp {
    std::array<Vec,6> source{}, delta{};
    std::size_t count=3;
    bool active=false;
    Vec map(Vec point) const {
        if (!active) return point;
        Vec offset{};
        float weight=0, proximity=0;
        for (std::size_t i=0;i<count;++i) {
            const Vec relative=point-source[i];
            const float square=dot(relative,relative);
            if (square<.0001f) return point+delta[i];
            const float radius=i==0 ? 31.f : i==1 ? 53.f : 57.f;
            const float near=std::max(0.f,1-square/(radius*radius));
            const float strength=near*near/square;
            offset=offset+delta[i]*strength;
            weight+=strength;
            proximity=std::max(proximity,near);
        }
        return weight>0 ? point+offset*(proximity/weight) : point;
    }
};
