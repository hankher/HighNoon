#pragma once
#include "GameVector.h"
#include <algorithm>
#include <cmath>
#include <vector>

struct AimRig {
    Vec shoulder, elbow, grip;
};

struct BakedAim {
    float minimum=0, spacing=0;
    std::vector<Vec> muzzle;
    bool continuous=false;

    Vec at(float frame) const {
        frame=std::clamp(frame,0.f,float(muzzle.size()-1));
        const auto a=static_cast<std::size_t>(frame);
        const auto b=std::min(a+1,muzzle.size()-1);
        return muzzle[a]+(muzzle[b]-muzzle[a])*(frame-float(a));
    }

    float sample(Vec position,Vec target,bool mirrored) const {
        if (!continuous) return float(view(position,target,mirrored));
        const float side=mirrored ? -1.f : 1.f;
        const Vec local{(target.x-position.x)*side,target.y-position.y};
        float frame=float(muzzle.size()-1)*.5f;
        for (int pass=0;pass<6;++pass) {
            const auto p=at(frame);
            const float angle=std::atan2(p.y-local.y,std::max(20.f,local.x-p.x))*57.2957795f;
            const float goal=std::clamp((angle-minimum)/spacing,0.f,float(muzzle.size()-1));
            frame+=(goal-frame)*.66f;
        }
        return frame;
    }

    int view(Vec position,Vec target,bool mirrored) const {
        const float side=mirrored ? -1.f : 1.f;
        const Vec local{(target.x-position.x)*side,target.y-position.y};
        int index=int(muzzle.size()/2);
        for (int pass=0;pass<3;++pass) {
            const auto origin=muzzle[index];
            const float angle=std::atan2(origin.y-local.y,std::max(20.f,local.x-origin.x))*57.2957795f;
            index=std::clamp(int(std::lround((angle-minimum)/spacing)),0,int(muzzle.size())-1);
        }
        return index;
    }

    Vec origin(Vec position,float frame,bool mirrored) const {
        const auto local=at(frame);
        return position+Vec{local.x*(mirrored ? -1.f : 1.f),local.y};
    }
};
