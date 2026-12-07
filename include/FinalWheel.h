#pragma once

#include <algorithm>
#include <array>
#include <cmath>

class FinalWheel {
public:
    enum class Phase { Loading, Spinning, PlayerTurn, Suspense, Empty, Firing, Breaking, Won, Lost };
    static constexpr int slots=6;
    static constexpr float fullTurn=6.28318530718f, slotStep=fullTurn/slots;

    struct Events { bool locked=false, empty=false, fired=false, shattered=false, won=false, lost=false; };

    static constexpr float outcomeCue=.42f, outcomeEnd=1.85f;

    void reset(bool forTieBreak=false) {
        *this=FinalWheel{};
        tieBreak=forTieBreak;
        if (tieBreak) rounds=0;
    }
    bool canSpin() const {
        return current==Phase::Loading && rounds>0 && (!tieBreak || insertion(rounds-1)>=1.f);
    }
    bool isTieBreak() const { return tieBreak; }
    bool playerTurn() const { return turnsPassed%2==0; }
    unsigned turnNumber() const { return turnsPassed+1; }
    bool pull() {
        if (current!=Phase::PlayerTurn) return false;
        go(Phase::Suspense);
        return true;
    }
    float outcomeAge() const {
        switch (current) {
        case Phase::Won: return (tieBreak ? fireTime : 0.f)+phaseAge;
        case Phase::Firing: return phaseAge;
        case Phase::Breaking: return fireTime+phaseAge;
        case Phase::Lost: return fireTime+breakTime+phaseAge;
        default: return -1.f;
        }
    }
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
        const int next=std::clamp(rounds+delta,tieBreak ? 0 : 1,slots-1);
        for(int i=rounds;i<next;++i) insertAge[i]=0;
        rounds=next;
    }

    bool start(int slot) {
        if (!canSpin() || slot<0 || slot>=slots) return false;
        firstSlot=selectedSlot=slot;
        go(Phase::Spinning);
        return true;
    }

    float angle() const {
        if (current==Phase::Loading) return 0;
        const float stop=fullTurn*4-(firstSlot+int(turnsPassed))*slotStep;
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
            if (current==Phase::Loading || current==Phase::PlayerTurn || current==Phase::Won ||
                current==Phase::Lost || dt<left) {
                phaseAge+=dt;
                break;
            }
            dt-=left;
            switch (current) {
            case Phase::Spinning:
                go(tieBreak ? Phase::PlayerTurn : Phase::Suspense);
                events.locked=true;
                break;
            case Phase::Suspense:
                if (occupied(selectedSlot)) {
                    go(Phase::Firing);
                    events.fired=true;
                } else if (tieBreak) {
                    go(Phase::Empty);
                    events.empty=true;
                } else {
                    go(Phase::Won);
                    events.won=true;
                }
                break;
            case Phase::Empty:
                // The next turn uses the next position in the same spin.
                ++turnsPassed;
                selectedSlot=(selectedSlot+1)%slots;
                go(playerTurn() ? Phase::PlayerTurn : Phase::Suspense);
                break;
            case Phase::Firing:
                if (tieBreak && !playerTurn()) {
                    go(Phase::Won);
                    events.won=true;
                } else {
                    go(Phase::Breaking);
                    events.shattered=true;
                }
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
    static constexpr float fireTime=.13f, breakTime=1.18f;
    bool tieBreak=false;
    int rounds=1, firstSlot=-1, selectedSlot=-1;
    unsigned turnsPassed=0;
    Phase current=Phase::Loading;
    float phaseAge=0;
    std::array<float,slots> insertAge{1,1,1,1,1,1};

    void go(Phase next) { current=next; phaseAge=0; }
    float duration() const {
        switch (current) {
        case Phase::Spinning: return 2.85f;
        case Phase::Suspense: return .83f;
        case Phase::Empty: return .65f;
        case Phase::Firing: return fireTime;
        case Phase::Breaking: return breakTime;
        default: return 0;
        }
    }
};
