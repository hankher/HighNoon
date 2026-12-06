#pragma once
#include "Duel.h"
#include "BonusAssistantLayout.h"
#include <array>

struct BonusTarget {
    Vec pos, anchor, velocity;
    float radius = 24;
    bool active = true;
    float amplitude = 0, speed = 0, phase = 0;
    int motion = 0;
};
enum class DebrisMaterial { Glass, Fruit, Wood };
struct TargetDebris {
    Vec pos, vel;
    float age, life, size, angle, spin;
    DebrisMaterial material;
};

class Bonus {
    std::mt19937 rng{std::random_device{}()};
    float finishDelay = -1;
    float debrisSound=0;
    float random(float a, float b) { return std::uniform_real_distribution<float>(a,b)(rng); }
    void breakTarget(const BonusTarget& target, Vec direction);
    void updateDebris(float dt);
public:
    int stage = 1, score = 0, shots = 0, hits = 0;
    float remaining = 15, countdown = 3, elapsed = 0;
    bool finished = false, started = false, failed = false, inside = false;
    Character player;
    Character assistant;
    std::vector<BonusTarget> targets;
    std::vector<Projectile> bullets;
    std::vector<TargetDebris> debris;
    std::vector<Event> events;

    void reset(int number);
    void update(float dt);
    void move(Vec point);
    bool click(Vec point);
    const char* introTitle() const;
    const char* introBody() const;
};
