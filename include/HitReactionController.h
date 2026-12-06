#pragma once

#include "GameVector.h"
#include <algorithm>
#include <array>

class HitReactionController {
public:
    enum class Zone { Head, Chest, Low };
    void hit(Vec direction,float height,bool critical,bool grounded) {
        zone=critical ? Zone::Head : height<86 ? Zone::Low : Zone::Chest;
        const int index=static_cast<int>(zone);
        const float force=grounded ? 5.f : critical ? 17.f : 13.f;
        const float sign=std::clamp(direction.x,-1.f,1.f);
        const float lift=zone==Zone::Low ? 5.3f : direction.y*3.f-1.5f;
        for (int i=0;i<3;++i) {
            const float distance=float(std::abs(i-index));
            const float weight=distance==0 ? 1.f : distance==1 ? .36f : .13f;
            auto& v=velocity[i];
            v.x=std::clamp(v.x+sign*force*weight*19.f,-400.f,400.f);
            v.y=std::clamp(v.y+lift*weight*19.f,-160.f,160.f);
        }
        supportVelocity=std::clamp(supportVelocity+sign*(grounded ? 1.8f :
                                     zone==Zone::Low ? 12.f : 7.f),-19.f,19.f);
        leanVelocity=std::clamp(leanVelocity+sign*(grounded ? 1.6f : critical ? 13.f : 9.f),-23.f,23.f);
        ++revision;
    }

    void step(float dt,float damping) {
        while (dt>0) {
            const float h=std::min(dt,1.f/120);
            const auto prior=positions;
            for (std::size_t i=0;i<positions.size();++i) {
                const Vec adjacent=prior[i==1 ? 2 : 1];
                const Vec coupling=(adjacent-prior[i])*(i==1 ? 44.f : 64.f);
                const float stiffness=i==0 ? 205.f : i==1 ? 159.f : 126.f;
                velocity[i]=velocity[i]+(prior[i]*-stiffness+coupling-velocity[i]*damping)*h;
                positions[i]=prior[i]+velocity[i]*h;
            }
            const float spring=1.f-.28f*fatigue;
            supportVelocity+=(-67.f*spring*support-(damping+1)*supportVelocity)*h;
            leanVelocity+=(-106.f*spring*lean-damping*.75f*leanVelocity)*h;
            support=std::clamp(support+supportVelocity*h,-1.4f,1.4f);
            lean=std::clamp(lean+leanVelocity*h,-1.25f,1.25f);
            dt-=h;
        }
    }

    Vec offset(Vec worldLocal,bool fallen) const {
        const auto smooth=[](float x) {
            x=std::clamp(x,0.f,1.f);
            return x*x*(3-2*x);
        };
        if (fallen) {
            const float lift=smooth(-worldLocal.y/26.f);
            const float lateral=smooth(std::abs(worldLocal.x)/92.f);
            return positions[1]*(.30f*lift)+Vec{3.f*lean,-2.4f*std::abs(support)}*(lateral*lift);
        }
        const float h=-worldLocal.y;
        const float head=smooth((h-145.f)/65.f), torso=smooth((h-62.f)/87.f);
        const float plant=smooth(h/74.f);
        const auto lower=positions[2]*(1-torso)+positions[1]*torso;
        const float knee=4*torso*(1-torso);
        const float shoulder=torso*(1-head*.65f);
        const float side=std::clamp(worldLocal.x/46.f,-1.f,1.f);
        const Vec balanceShift{support*(7.f*knee+2.f*shoulder)+lean*8.f*shoulder,
                               (4.f*std::abs(support)+2.1f*fatigue)*knee+
                               lean*side*2.2f*shoulder};
        return ((lower*(1-head)+positions[0]*head)+balanceShift)*plant;
    }

    void setFatigue(float value) { fatigue=value; }
    float balance() const { return std::abs(support)+std::abs(supportVelocity)*.037f; }

    bool active() const {
        if (fatigue>0 || std::abs(lean)>.008f || std::abs(support)>.008f) return true;
        for (const auto p:positions) if (dot(p,p)>.0025f) return true;
        return false;
    }

    unsigned revision=0;
    Zone zone=Zone::Chest;
private:
    std::array<Vec,3> positions{},velocity{};
    float support=0,supportVelocity=0,lean=0,leanVelocity=0,fatigue=0;
};
