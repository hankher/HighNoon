#pragma once

#include <btBulletDynamicsCommon.h>
#include <glm/glm.hpp>
#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace physical {

inline constexpr float stepSeconds = 1.f / 180.f;
using Matrices = std::vector<glm::mat4>;

enum Part { Pelvis, Chest, Head, RightArm, RightForearm, LeftArm, LeftForearm,
            RightThigh, RightShin, RightFoot, LeftThigh, LeftShin, LeftFoot, PartCount };
using Rig = std::array<int, PartCount>;

struct Skeleton {
    std::vector<int> parents;
    Matrices restLocal;
    Rig nodes{};
    std::array<int, 2> toes{{-1, -1}};
};

struct JointDefinition {
    Part parent, child;
    bool hinge;
    btTransform parentFrame, childFrame;
    btVector3 limits;
};

class SkeletonPhysicsMapper {
public:
    SkeletonPhysicsMapper(Skeleton skeleton, const Matrices& referenceWorld);
    const Skeleton& skeleton() const { return hierarchy; }
    const Matrices& referencePose() const { return reference; }
    const std::vector<JointDefinition>& joints() const { return connections; }
    btTransform body(Part part, const glm::mat4& boneWorld) const;
    glm::mat4 bone(Part part, const btTransform& com) const;
    Matrices renderPose(const Matrices& animatedLocal,
                        const std::array<btTransform, PartCount>& bodies) const;
    std::unique_ptr<btCollisionShape> shape(Part part) const;
    static btTransform rigid(const glm::mat4& matrix);
    static glm::mat4 matrix(const btTransform& transform);
private:
    Skeleton hierarchy;
    Matrices reference;
    std::array<btTransform, PartCount> boneToBody;
    std::array<glm::mat4, PartCount> bodyToBone;
    std::array<btVector3, PartCount> dimensions;
    std::vector<JointDefinition> connections;
};

enum class Mode { Tracking, Balancing, Recovering, Free };
enum class Style { Natural, Cinematic, Arcade };
enum class Behavior { Stable, Alert, Disturbed, Recovering, Staggering, LosingBalance,
                      Falling, GroundContact, Settling };

struct Contact {
    btVector3 point, normal;
    float impulse, distance;
    int part, other;
};

struct Settings {
    float jointStrength = 1.f;
    float balanceStrength = 1.f;
    bool selfCollision = true;
    float jointDamping = 1.f;
    float pelvisAssist = 1.f;
    float transition = .2f;
    float friction = .73f;
    bool legacyContact = false;
    bool footCcd = false;
};

struct Intent {
    bool ready = false;
    bool protect = false;
    float extendedAim = 0;
    float aimElevation = 0;
};

struct StyleSettings {
    float tempo, recoveryTime, stepHeight, reach, playback;
};

const StyleSettings& styleSettings(Style style);

struct BalanceState {
    btVector3 center{0,0,0}, velocity{0,0,0}, reaction{0,0,0};
    btVector3 pressure{0,0,0}, capture{0,0,0};
    std::array<bool, 2> grounded{};
    std::vector<glm::vec2> support;
    float margin = -1;
    float captureMargin = -1, supportHeight = 0, supportConfidence = 0;
};

class PhysicalBehaviorController {
public:
    Behavior update(const BalanceState& balance, bool stepping, bool torsoContact,
                    float tilt, float angularSpeed, float poseError, Mode requested, bool ready=false);
    Behavior state() const { return active; }
    float drive() const { return authority; }
private:
    Behavior active = Behavior::Stable;
    float authority = 1.f, lostTime = 0, settledTime = 0;
};

class BalanceController {
public:
    void observe(const std::vector<Contact>& contacts, btVector3 center, btVector3 velocity);
    const BalanceState& state() const { return current; }
    bool stepping() const { return movingFoot>=0; }
    float apply(btRigidBody& pelvis, const btTransform& reference, Mode mode,
                float strength, float assist, float control, float* work=nullptr) const;
    void planStep(Matrices& goal, const Skeleton& skeleton, const StyleSettings& style,
                  const std::array<btVector3,2>& ankles, float seconds, bool mayStep);
private:
    BalanceState current;
    int movingFoot = -1;
    btVector3 stepOrigin{0,0,0}, stepTarget{0,0,0};
    std::array<btVector3,2> stance{{{0,0,0},{0,0,0}}};
    float stepAge = 0, cooldown = 0, supportAge = 0;
};

class PhysicalAnimationController {
public:
    static btQuaternion target(const JointDefinition& joint, const btTransform& goalA,
                               const btTransform& goalB);
    static float track(const JointDefinition& joint, btRigidBody& a, btRigidBody& b,
                       const btQuaternion& target, float strength, float damping, float seconds,
                       bool* limited=nullptr, btVector3 weightTorque={0,0,0}, float aim=0);
};

struct Metrics {
    float anchorMax = 0, lengthMax = 0, renderMax = 0, trackingRms = 0;
    float penetration = 0, groundPenetration = 0, angularSpeedMax = 0, linearSpeedMax = 0;
    unsigned selfContacts = 0, groundContacts = 0;
    unsigned motorLimits = 0;
    int deepestPart = -1, worstJoint = -1;
    float assist = 0, motorWork = 0, assistWork = 0, externalWork = 0;
    float kinetic = 0, potential = 0, velocityChange = 0, angularChange = 0;
};

class PhysicalCharacter {
public:
    PhysicalCharacter(SkeletonPhysicsMapper mapper, const Matrices& startingGoal,
                      const Matrices& priorGoal, Settings settings = {});
    ~PhysicalCharacter();
    PhysicalCharacter(const PhysicalCharacter&) = delete;
    PhysicalCharacter& operator=(const PhysicalCharacter&) = delete;

    void tick(const Matrices& goal, Mode requested, Style style, Intent intent = {});
    void setSelfCollision(bool enabled);
    void disturb(Part part, btVector3 impulse, btVector3 offset);
    std::array<btTransform, PartCount> transforms(float interpolation = 1) const;
    btVector3 linearVelocity(Part part) const;
    btVector3 angularVelocity(Part part) const;
    void debugDraw(btIDebugDraw& drawing);
    const SkeletonPhysicsMapper& mapper() const { return mapping; }
    const BalanceState& balance() const { return balanceController.state(); }
    const std::vector<Contact>& contacts() const { return points; }
    const Matrices& targetPose() const { return targetWorld; }
    Mode mode() const { return currentMode; }
    Behavior behavior() const { return behaviorController.state(); }
    Metrics metrics(const Matrices& rendered, const std::array<btTransform, PartCount>& shown) const;
    Settings controls;
private:
    struct Body {
        std::unique_ptr<btCollisionShape> shape;
        btRigidBody rigid;
        btTransform previous;
        Body(float mass, std::unique_ptr<btCollisionShape> collision, const btTransform& initial);
    };
    SkeletonPhysicsMapper mapping;
    btDefaultCollisionConfiguration config;
    btCollisionDispatcher dispatcher{&config};
    btDbvtBroadphase broadphase;
    btSequentialImpulseConstraintSolver solver;
    btBoxShape floorShape{{8.f,.12f,8.f}};
    btRigidBody floor{0,nullptr,&floorShape};
    std::array<std::unique_ptr<Body>, PartCount> bodies;
    std::vector<std::unique_ptr<btTypedConstraint>> constraints;
    btDiscreteDynamicsWorld world{&dispatcher, &broadphase, &solver, &config};
    std::vector<Contact> points;
    Matrices targetWorld;
    BalanceController balanceController;
    PhysicalBehaviorController behaviorController;
    Mode currentMode = Mode::Balancing;
    float assist = 0, motorWork = 0, assistWork = 0, externalWork = 0;
    float velocityChange = 0, angularChange = 0, poseError = 0;
    float friction = -1.f;
    float braceAuthority = 0;
    unsigned motorLimits = 0;

    void observe();
};

class Clock {
public:
    void advance(float seconds, const std::function<void()>& tick, float playback=1.f);
    void singleStep(const std::function<void()>& tick);
    void hitStop(float seconds);
    float interpolation() const { return interpolate ? remainder / stepSeconds : 1.f; }
    bool paused = false;
    float speed = 1.f;
private:
    float remainder = 0;
    float freeze = 0;
    bool interpolate = false;
};

} // namespace physical
