#pragma once

#include "CharacterHitPose.h"
#include <vector>

struct Wound {
    Vec pos;
    bool critical;
    float age=0;
    std::optional<CharacterHitPose::Attachment> attachment;
};

class CharacterDamageState {
public:
    enum class Severity { Healthy, Light, Heavy, Down };
    void noteHit(bool critical,std::size_t segment,bool down) {
        severity=down ? Severity::Down : severity!=Severity::Healthy || critical ? Severity::Heavy : Severity::Light;
        if (segment<trauma.size()) ++trauma[segment];
    }
    float fatigue() const {
        return severity==Severity::Heavy ? 1.f : severity==Severity::Light ? .35f : 0.f;
    }
    Severity severity=Severity::Healthy;
    bool sleeveDetached=false;
    std::array<unsigned,CharacterHitPose::SegmentCount> trauma{};
};
