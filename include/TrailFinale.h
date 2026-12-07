#pragma once

#include "GameVector.h"
#include <algorithm>
#include <initializer_list>

class TrailFinale {
public:
    enum class Phase { Inactive, Approach, Aim, Shot, HorseApproach, Mount, Ride, Result };
    struct Events { bool bell=false, result=false; };

    static constexpr Vec bellPosition{967,305};
    static constexpr std::initializer_list<Vec> bellOutline{
        {-11,-27},{12,-27},{19,-17},{21,2},{27,19},{33,23},{25,27},
        {5,28},{4,32},{-4,32},{-5,28},{-25,27},{-33,23},{-25,16},{-20,1},{-18,-16}
    };
    static constexpr Vec standingHip{382,482};
    static constexpr Vec shoulderOffset{13,-60};
    static constexpr Vec aimShoulder{standingHip.x+shoulderOffset.x,standingHip.y+shoulderOffset.y};
    static constexpr float armReach=78.f, barrelLength=21.f;
    static constexpr int bellBonus=500;
    static constexpr float bulletSpeed=5400.f;

    void start(int score) {
        *this=TrailFinale{};
        originalScore=score;
        phase=Phase::Approach;
    }
    void close() { phase=Phase::Inactive; }
    bool active() const { return phase!=Phase::Inactive; }
    Phase state() const { return phase; }
    float age() const { return phaseAge; }
    float sinceShot() const { return shotAge; }
    float progress() const {
        const float length=duration(phase);
        return length>0 ? std::clamp(phaseAge/length,0.f,1.f) : 0.f;
    }
    bool hitBell() const { return hit; }
    Vec shotTarget() const { return aim; }
    Vec shotOrigin() const { return muzzle; }
    Vec shotEnd() const { return impact; }
    float travelTime() const { return flyTime; }
    int baseScore() const { return originalScore; }
    int totalScore() const { return originalScore+(hit ? bellBonus : 0); }

    bool shoot(Vec point) {
        if (phase!=Phase::Aim) return false;
        aim=point;
        const Vec offset=aim-aimShoulder;
        const float distance=length(offset);
        const Vec direction=distance>0 ? offset*(1.f/distance) : Vec{1,0};
        muzzle=aimShoulder+direction*(armReach+barrelLength);
        float travel=1500.f;
        // 子彈飛過瞄準點後會繼續前進，並停在最先碰到的鐘身邊緣。
        Vec edgeStart=bellPosition+*(bellOutline.end()-1);
        for (Vec vertex : bellOutline) {
            const Vec edgeEnd=bellPosition+vertex;
            const Vec edge=edgeEnd-edgeStart;
            const Vec relative=edgeStart-muzzle;
            edgeStart=edgeEnd;
            const float denominator=cross(direction,edge);
            if (std::abs(denominator)<.0001f) continue;
            const float along=cross(relative,edge)/denominator;
            const float onEdge=cross(relative,direction)/denominator;
            if (along>=0 && along<=travel && onEdge>=0 && onEdge<=1) {
                travel=along;
                hit=true;
            }
        }
        impact=muzzle+direction*travel;
        flyTime=travel/bulletSpeed;
        shotAge=0;
        go(Phase::Shot);
        return true;
    }

    Events update(float dt) {
        Events events;
        if (!active() || dt<=0) return events;
        if (shotAge>=0) {
            const float previous=shotAge;
            shotAge+=dt;
            events.bell=hit && previous<flyTime && shotAge>=flyTime;
        }
        while (dt>0) {
            const float length=duration(phase);
            if (length==0) break;
            const float remaining=length-phaseAge;
            if (dt<remaining) {
                phaseAge+=dt;
                break;
            }
            dt-=remaining;
            switch (phase) {
                case Phase::Approach: go(Phase::Aim); break;
                case Phase::Shot: go(Phase::HorseApproach); break;
                case Phase::HorseApproach: go(Phase::Mount); break;
                case Phase::Mount: go(Phase::Ride); break;
                case Phase::Ride: go(Phase::Result); events.result=true; break;
                default: return events;
            }
        }
        return events;
    }

private:
    Phase phase=Phase::Inactive;
    float phaseAge=0,shotAge=-1;
    bool hit=false;
    int originalScore=0;
    Vec aim,muzzle,impact;
    float flyTime=0;

    static float cross(Vec a,Vec b) { return a.x*b.y-a.y*b.x; }

    void go(Phase next) { phase=next; phaseAge=0; }
    static float duration(Phase phase) {
        switch (phase) {
            case Phase::Approach: return 1.6f;
            case Phase::Shot: return 1.5f;
            case Phase::HorseApproach: return 2.3f;
            case Phase::Mount: return 1.35f;
            case Phase::Ride: return 3.15f;
            default: return 0.f;
        }
    }
};
