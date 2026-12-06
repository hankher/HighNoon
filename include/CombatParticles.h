#pragma once
#include "GameVector.h"
#include <random>
#include <vector>

enum class ParticleKind { Blood, BloodMist, ClothDust, GroundDust };
struct Particle {
    Vec pos, vel;
    float life, duration, size, groundY;
    ParticleKind kind;
};
struct GroundStain {
    Vec pos;
    float radius, smear;
    float age=0, spread=0;
};

class CombatParticles {
public:
    void reset();
    void impact(Vec point,Vec direction,bool critical,float groundY,float intensity=1);
    void dust(Vec point,float direction,int amount);
    void groundBlood(Vec point,float direction);
    void groundedHit(Vec point,Vec direction,float groundY);
    void update(float dt);
    const std::vector<Particle>& airborne() const { return particles; }
    const std::vector<GroundStain>& stains() const { return groundStains; }

private:
    std::mt19937 rng{std::random_device{}()};
    std::vector<Particle> particles;
    std::vector<GroundStain> groundStains;
    float random(float a,float b) { return std::uniform_real_distribution<float>(a,b)(rng); }
};
