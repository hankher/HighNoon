#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include <random>
#include "Ragdoll.h"
#include "CombatParticles.h"
#include "AimRig.h"
#include "CharacterDamageState.h"
#include "GameFeel.h"
#include "EnemyDifficultyProfile.h"
#include "HitReactionController.h"
#include "WeaponProfile.h"
#include "LethalImpact.h"
#include <optional>

inline bool inReadyZone(Vec point) {
    return length(point - Vec{85,635}) <= 57;
}

struct ShotEffect {
    Vec origin, direction;
    float age = 0;
    static constexpr float duration = .38f;
};

struct Revolver {
    int ammo = 6;
    float cooldown = 0;
    float cycle = .18f;

    bool fire() {
        if (ammo == 0 || cooldown > 0) return false;
        --ammo;
        cooldown = cycle;
        return true;
    }

    void update(float dt) { cooldown = std::max(0.f, cooldown - dt); }
};
struct Character {
    Ragdoll ragdoll;
    std::optional<AimRig> aimRig;
    std::optional<BakedAim> bakedAim;
    std::optional<Vec> liveMuzzle;
    Vec liveBarrel{1,0};
    LiveImpact liveImpact;
    FinalTrigger finalTrigger;
    FinalTriggerPhase firedLast=FinalTriggerPhase::Inactive;
    bool livePose=false, liveGunHeld=false;
    bool physicalPose=false;
    std::vector<LiveImpact> physicalImpacts;
    std::optional<CharacterHitPose> hitPose;
    HitReactionController reactionLayer;
    bool awaitVisualGround=false;
    std::optional<Vec> visualGround;
    int appearance = 0;
    std::vector<Wound> marks;
    CharacterDamageState damageState;
    std::vector<ShotEffect> muzzleEffects;
    float tilt = 0, angularSpeed = 0, bodySpeed = 0, impactLift = 0, twist = 0;
    float stepStart = 0, stepAge = 1, knockdownTime = 0;
    bool playerSide = true, landed = false;
    Vec pos, aim{640, 400};
    float hp = 100, recoil = 0, fall = 0, hit = 0;
    bool aiWeaponReady=true;
    Revolver gun;

    bool alive() const { return hp > 0; }
    void update(float dt);
    void react(Vec direction, float height, bool critical);
};
struct Projectile {
    Vec pos, prev, vel;
    bool player;
    float life = 1.5f;
    bool finalShot=false;
};

enum class State { Waiting, Countdown, Fighting, Resolving, Win, Lose, Draw };
enum class Event { Ready, Tick, Fire, Shot, Impact, Win, Lose, Empty, Glass, PartLand, BodyLand, GroundImpact, ReadyCancelled, ShotNickel, ShotBrass, Count };

struct RoundScore {
    int accuracy = 0, speed = 0, health = 0, base = 0;
    int total() const { return accuracy + speed + health + base; }
};

class Duel {
public:
    void reset(int level = 1);
    void move(Vec point);
    void click();
    void update(float wallTime);
    void setFinalTriggerDiagnostic(FinalTriggerPhase phase) { finalTriggerDiagnostic=phase; }
    void setReplaySeed(unsigned seed) { rng.seed(seed); }

    Vec cameraOffset() const { return feedback.offset(); }
    Vec aimPoint() const { return mouse - cameraOffset(); }
    float viewProgress() const { return std::clamp(round-1,0,8)/8.f; }
    bool canShoot() const {
        if (state==State::Resolving && player.finalTrigger.active() && player.gun.ammo>0) return true;
        const bool followUp = (state == State::Resolving || state == State::Win) && !enemy.alive();
        return player.alive() && (state == State::Fighting || followUp);
    }

    RoundScore result;
    Character player, enemy;
    std::vector<Projectile> bullets;
    CombatParticles effects;
    std::vector<Event> events;
    GameFeelConfig feel;
    EnemyDifficulty difficulty = EnemyDifficulty::Hard;
    ImpactFeedbackSystem feedback;

    State state = State::Waiting;
    float countdown = 3, enemyTimer = 0, resolve = 0, elapsed = 0, motionDt = 0;
    int round = 1, score = 0, shots = 0, hits = 0;
    Vec mouse;
    bool inside = false;

private:
    void shoot(Character& actor, Vec target, bool own, bool steadyAim=false);
    void impact(Character& actor, Vec point, Vec direction, bool own, bool critical,
                std::optional<std::size_t> segment);
    void updateLanding(Character& actor, float dt);
    void updateFireState(float dt);
    void updateOpponent(float dt, const EnemyDifficultyProfile& profile);
    void updateProjectiles(float dt);
    void updateSettlement(float dt);

    float random(float low, float high) {
        return std::uniform_real_distribution<float>(low, high)(rng);
    }

    std::mt19937 rng{std::random_device{}()};
    bool pendingRealtimeTrigger=false;
    FinalTriggerPhase finalTriggerDiagnostic=FinalTriggerPhase::Inactive;
    void armFinalTrigger(Character& actor, bool own);
    void updateFinalTrigger(Character& actor, bool own, float dt);
    Vec opponentTarget, previousObservation;
    float opponentRecovery = 0;
    bool opponentTracking = false;
};
