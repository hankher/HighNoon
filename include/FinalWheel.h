#pragma once

#include <algorithm>
#include <array>
#include <cmath>

class FinalWheel {
public:
    enum class Phase { Loading, Spinning, Suspense, Firing, Breaking, Won, Lost };
    static constexpr int slots=6;
    static constexpr float fullTurn=6.28318530718f, slotStep=fullTurn/slots;

    struct Events { bool locked=false, fired=false, shattered=false, won=false, lost=false; };

    void reset() { *this=FinalWheel{}; }
    int loaded() const { return rounds; }
    bool occupied(int slot) const { return slot>=0 && slot<rounds; }
    int selected() const { return selectedSlot; }
    Phase phase() const { return current; }
    float age() const { return phaseAge; }
    float remaining() const { return std::max(0.f, duration()-phaseAge); }
    float insertion(int slot) const { return std::clamp(insertAge[slot]/.36f,0.f,1.f); }
    float successChance() const { return float(slots-rounds)/slots; }

    void change(int delta) {
        if (current!=Phase::Loading) return;
        const int next=std::clamp(rounds+delta,1,slots-1);
        for(int i=rounds;i<next;++i) insertAge[i]=0;
        rounds=next;
    }

    bool start(int slot) {
        if (current!=Phase::Loading || slot<0 || slot>=slots) return false;
        selectedSlot=slot;
        go(Phase::Spinning);
        return true;
    }

    float angle() const {
        if (current==Phase::Loading) return 0;
        const float stop=fullTurn*4-selectedSlot*slotStep;
        if (current!=Phase::Spinning) return stop;
        const float u=std::clamp(phaseAge/duration(),0.f,1.f);
        return stop*(1-(1-u)*(1-u)*(1-u));
    }

    Events update(float dt) {
        Events events;
        if (dt<=0) return events;
        for(auto& time:insertAge) time=std::min(1.f,time+dt);
        while (dt>0) {
            const float left=remaining();
            if (current==Phase::Loading || current==Phase::Won || current==Phase::Lost || dt<left) {
                phaseAge+=dt;
                break;
            }
            dt-=left;
            switch (current) {
            case Phase::Spinning:
                go(Phase::Suspense);
                events.locked=true;
                break;
            case Phase::Suspense:
                if (occupied(selectedSlot)) {
                    go(Phase::Firing);
                    events.fired=true;
                } else {
                    go(Phase::Won);
                    events.won=true;
                }
                break;
            case Phase::Firing:
                go(Phase::Breaking);
                events.shattered=true;
                break;
            case Phase::Breaking:
                go(Phase::Lost);
                events.lost=true;
                break;
            default:
                return events;
            }
        }
        return events;
    }

private:
    int rounds=1, selectedSlot=-1;
    Phase current=Phase::Loading;
    float phaseAge=0;
    std::array<float,slots> insertAge{1,1,1,1,1,1};

    void go(Phase next) { current=next; phaseAge=0; }
    float duration() const {
        switch (current) {
        case Phase::Spinning: return 2.85f;
        case Phase::Suspense: return .83f;
        case Phase::Firing: return .13f;
        case Phase::Breaking: return 1.18f;
        default: return 0;
        }
    }
};
