#pragma once

#include "GameVector.h"
#include <algorithm>
#include <array>
#include <istream>
#include <sstream>
#include <string>

struct GameFeelConfig {
    float hitStop=.045f, decisiveStop=.065f, shotShake=2.8f, impactShake=5.8f;
    float shakeDecay=.105f, blendTime=.115f, slowScale=.54f, slowHold=.22f, slowRecovery=.32f;
    float damping=13.f, particles=.85f, volume=1.f;

    bool load(std::istream& input) {
        GameFeelConfig candidate;
        struct Field { const char* key; float GameFeelConfig::* value; float low, high; };
        const std::array<Field,12> fields{{
            {"hit_stop",&GameFeelConfig::hitStop,0,.15f},{"decisive_stop",&GameFeelConfig::decisiveStop,0,.18f},
            {"shot_shake",&GameFeelConfig::shotShake,0,12},{"impact_shake",&GameFeelConfig::impactShake,0,14},
            {"shake_decay",&GameFeelConfig::shakeDecay,.03f,.35f},{"blend_time",&GameFeelConfig::blendTime,.03f,.3f},
            {"slow_scale",&GameFeelConfig::slowScale,.25f,1},{"slow_hold",&GameFeelConfig::slowHold,0,.6f},
            {"slow_recovery",&GameFeelConfig::slowRecovery,.04f,.8f},{"damping",&GameFeelConfig::damping,6,30},
            {"particles",&GameFeelConfig::particles,0,2},{"volume",&GameFeelConfig::volume,0,1.5f}
        }};
        for (std::string line;std::getline(input,line);) {
            std::istringstream row(line.substr(0,line.find('#')));
            std::string name, extra;
            float value;
            if (!(row>>name)) continue;
            const auto field=std::find_if(fields.begin(),fields.end(),[&](auto f){return name==f.key;});
            if (field==fields.end() || !(row>>value) || row>>extra ||
                !std::isfinite(value) || value<field->low || value>field->high) return false;
            candidate.*(field->value)=value;
        }
        *this=candidate;
        return true;
    }
};

class ImpactFeedbackSystem {
public:
    void useDirectionalJolt() { directional=true; }
    void shot(float strength) {
        shake=std::max(shake,strength);
        if (directional) jolt({-.30f,.45f},strength*.72f);
    }
    void impact(Vec point,bool decisive,const GameFeelConfig& config,float intensity=1.f) {
        freeze=std::max(freeze,decisive ? config.decisiveStop : config.hitStop*intensity);
        const float force=config.impactShake*(decisive ? std::max(1.30f,intensity) : intensity);
        shake=std::max(shake,force);
        if (directional) jolt({point.x<640 ? -1.f : 1.f,.28f},force);
        joltDuration=config.shakeDecay*1.24f;
        flashPoint=point;
        flash=.082f;
        if (decisive) slowAge=0;
    }
    float advance(float wall,const GameFeelConfig& config) {
        clock+=wall;
        joltAge+=wall;
        flash=std::max(0.f,flash-wall);
        shake*=std::exp(-3.f*wall/config.shakeDecay);
        const float held=std::min(wall,freeze);
        freeze-=held;
        const float active=wall-held;
        const float t=std::clamp((slowAge-config.slowHold)/config.slowRecovery,0.f,1.f);
        slowAge=std::min(2.f,slowAge+active);
        scale=config.slowScale+(1-config.slowScale)*(t*t*(3-2*t));
        return active*scale;
    }
    Vec offset() const {
        if (!directional) return {std::sin(clock*96)*shake,std::sin(clock*73)*shake*.42f};
        const float phase=std::clamp(joltAge/joltDuration,0.f,1.f);
        const float remaining=1-phase;
        // A single push, then a small rebound, with zero slope at the endpoints.
        const float pulse=phase*phase*remaining*remaining*remaining*(36-50*phase);
        return previousOffset*(remaining*remaining)+joltVector*pulse;
    }
    float freeze=0, scale=1, flash=0;
    Vec flashPoint;

private:
    void jolt(Vec direction,float strength) {
        previousOffset=offset();
        joltVector=direction*strength;
        joltAge=0;
    }
    float shake=0, clock=0, slowAge=2;
    bool directional=false;
    float joltAge=1, joltDuration=.13f;
    Vec previousOffset{},joltVector{};
};
