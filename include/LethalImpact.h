#pragma once

#include "GameVector.h"
#include <cstddef>

enum class ImpactGrade { Light, Heavy, Lethal, HeadshotKill };

struct LiveImpact {
    ImpactGrade grade=ImpactGrade::Light;
    Vec point, direction;
    std::size_t segment=1;
    unsigned sequence=0;

    static ImpactGrade gradeHit(bool critical,bool fatal,float health,std::size_t zone) {
        if (fatal) return critical ? ImpactGrade::HeadshotKill : ImpactGrade::Lethal;
        return critical || (health<=40 && zone<3) ? ImpactGrade::Heavy : ImpactGrade::Light;
    }
    float intensity() const {
        switch (grade) {
        case ImpactGrade::Light: return .82f;
        case ImpactGrade::Heavy: return 1.16f;
        case ImpactGrade::Lethal: return 1.34f;
        case ImpactGrade::HeadshotKill: return 1.54f;
        }
        return 1;
    }
};

enum class FinalTriggerPhase { Inactive, Triggering, Falling, Ground, Spent };

inline const char* triggerName(FinalTriggerPhase phase) {
    switch (phase) {
    case FinalTriggerPhase::Triggering: return "triggering";
    case FinalTriggerPhase::Falling: return "falling";
    case FinalTriggerPhase::Ground: return "ground";
    default: return "inactive";
    }
}
inline const char* impactName(ImpactGrade grade) {
    switch (grade) {
    case ImpactGrade::Light: return "light";
    case ImpactGrade::Heavy: return "heavy";
    case ImpactGrade::Lethal: return "lethal";
    case ImpactGrade::HeadshotKill: return "headshot-kill";
    }
    return "unknown";
}

struct FinalTrigger {
    FinalTriggerPhase phase=FinalTriggerPhase::Inactive;
    float age=0, window=0, delay=0;
    bool requested=false;
    FinalTriggerPhase minimumPhase=FinalTriggerPhase::Triggering;

    bool active() const {
        return phase==FinalTriggerPhase::Triggering || phase==FinalTriggerPhase::Falling ||
               phase==FinalTriggerPhase::Ground;
    }
    void begin(float seconds,float fireDelay,bool queued,FinalTriggerPhase minimum=FinalTriggerPhase::Triggering) {
        phase=FinalTriggerPhase::Triggering;
        age=0;
        window=seconds;
        delay=fireDelay;
        requested=queued;
        minimumPhase=minimum;
    }
    void advance(float dt,bool ground,bool held) {
        if (!active()) return;
        age+=dt;
        if (!held || age>=window) { phase=FinalTriggerPhase::Spent; return; }
        if (ground) phase=FinalTriggerPhase::Ground;
        else if (age>=.14f) phase=FinalTriggerPhase::Falling;
    }
    bool due() const { return active() && requested && age>=delay && phase>=minimumPhase; }
    void spend() { phase=FinalTriggerPhase::Spent; }
};
