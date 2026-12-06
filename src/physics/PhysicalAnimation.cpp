#include "physics/PhysicalAnimation.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace physical {
namespace {

constexpr std::array<float, PartCount> masses{15,22,5,3,2,3,2,8,5,1.4f,8,5,1.4f};
constexpr short groundGroup = 1, bodyGroup = 2;

btVector3 bullet(glm::vec3 v) { return {v.x,v.y,v.z}; }
glm::vec3 glmVector(const btVector3& v) { return {v.x(),v.y(),v.z()}; }
glm::vec3 position(const glm::mat4& m) { return glm::vec3(m[3]); }

btVector3 bounded(const btVector3& value, float maximum) {
    const float length = value.length();
    return length > maximum ? value * (maximum / length) : value;
}

btVector3 rotationVector(btQuaternion q) {
    q.normalize();
    if (q.w() < 0) q = -q;
    const btVector3 vector(q.x(), q.y(), q.z());
    const float length = vector.length();
    return length > 1e-6f ? vector * (2.f * std::atan2(length, q.w()) / length) : vector * 2.f;
}

glm::vec3 unit(glm::vec3 v, glm::vec3 fallback) {
    return glm::length(v) > 1e-5f ? glm::normalize(v) : fallback;
}

glm::mat4 rotateAbout(const glm::mat4& m, glm::vec3 point, glm::quat rotation) {
    return glm::translate(glm::mat4(1), point) * glm::mat4_cast(rotation) *
           glm::translate(glm::mat4(1), -point) * m;
}

glm::quat turn(glm::vec3 from, glm::vec3 to) {
    const auto q = shortestArcQuat(bullet(unit(from,{1,0,0})), bullet(unit(to,{1,0,0})));
    return {q.w(),q.x(),q.y(),q.z()};
}

float cross(glm::vec2 a, glm::vec2 b) { return a.x*b.y-a.y*b.x; }

std::vector<glm::vec2> hull(std::vector<glm::vec2> points) {
    std::sort(points.begin(), points.end(), [](auto a, auto b) {
        return a.x != b.x ? a.x < b.x : a.y < b.y;
    });
    points.erase(std::unique(points.begin(), points.end()), points.end());
    if (points.size() < 3) return points;
    std::vector<glm::vec2> result;
    const auto append = [&](glm::vec2 point, std::size_t first) {
        while (result.size() >= first + 2 &&
               cross(result.back()-result[result.size()-2], point-result.back()) <= 0)
            result.pop_back();
        result.push_back(point);
    };
    for (const auto point : points) append(point, 0);
    const auto lower = result.size();
    for (std::size_t i = points.size()-1; i-- > 0;) append(points[i], lower-1);
    result.pop_back();
    return result;
}

float supportMargin(const std::vector<glm::vec2>& support, glm::vec2 center) {
    if (support.empty()) return -1;
    if (support.size() == 1) return -glm::length(center-support.front());
    float margin = 100.f;
    for (std::size_t i = 0; i < support.size(); ++i) {
        const auto start = support[i];
        const auto edge = support[(i+1) % support.size()] - start;
        margin = std::min(margin, cross(edge,center-start) / glm::length(edge));
    }
    if (support.size() == 2) {
        const auto edge = support[1]-support[0];
        const float t = std::clamp(glm::dot(center-support[0],edge)/glm::dot(edge,edge),0.f,1.f);
        return -glm::length(center-(support[0]+t*edge));
    }
    return margin;
}

btRigidBody::btRigidBodyConstructionInfo bodyInfo(float mass, btCollisionShape* shape) {
    btVector3 inertia(0,0,0);
    shape->calculateLocalInertia(mass,inertia);
    return {mass,nullptr,shape,inertia};
}

} // namespace

btTransform SkeletonPhysicsMapper::rigid(const glm::mat4& m) {
    const auto x = unit(glm::vec3(m[0]), {1,0,0});
    const glm::vec3 rawY = m[1];
    const auto y = unit(rawY - x * glm::dot(rawY,x), {0,1,0});
    const auto z = glm::cross(x,y);
    const auto q = glm::normalize(glm::quat_cast(glm::mat3(x,y,z)));
    return btTransform(btQuaternion(q.x,q.y,q.z,q.w),bullet(position(m)));
}

glm::mat4 SkeletonPhysicsMapper::matrix(const btTransform& transform) {
    glm::mat4 result(1);
    transform.getOpenGLMatrix(glm::value_ptr(result));
    return result;
}

SkeletonPhysicsMapper::SkeletonPhysicsMapper(Skeleton skeleton, const Matrices& referenceWorld)
    : hierarchy(std::move(skeleton)), reference(referenceWorld) {
    if (hierarchy.parents.size() != reference.size() || hierarchy.restLocal.size() != reference.size())
        throw std::invalid_argument("Skeleton sizes differ");
    std::vector<bool> mapped(reference.size());
    for (std::size_t node=0; node<reference.size(); ++node) {
        if (hierarchy.parents[node] < -1 || hierarchy.parents[node] >= int(node))
            throw std::invalid_argument("Skeleton must be in parent-first order");
        const float determinant = glm::determinant(glm::mat3(reference[node]));
        if (!std::isfinite(determinant) || determinant <= 1e-10f)
            throw std::invalid_argument("Reference contains a singular or reflected basis");
    }
    for (const int node : hierarchy.nodes) {
        if (node < 0 || node >= int(reference.size()) || mapped[node])
            throw std::invalid_argument("Missing or duplicate physical bone");
        mapped[node] = true;
    }
    const auto point = [&](Part part) { return position(reference[hierarchy.nodes[part]]); };
    const auto install = [&](Part part, const btTransform& transform) {
        const auto& boneWorld = reference[hierarchy.nodes[part]];
        boneToBody[part] = rigid(boneWorld).inverse() * transform;
        bodyToBone[part] = matrix(transform.inverse()) * boneWorld;
    };
    const auto capsule = [&](Part part, glm::vec3 end, float radius) {
        const auto start = point(part);
        const auto axis = end - start;
        const auto direction = unit(axis,{0,1,0});
        const float length = glm::length(axis);
        dimensions[part] = {radius, std::max(.02f,length*.76f-2*radius),0};
        install(part,btTransform(shortestArcQuat({0,1,0},bullet(direction)), bullet((start+end)*.5f)));
    };
    capsule(Pelvis,glm::mix(point(Pelvis),point(Chest),.42f),.105f);
    capsule(Chest,glm::mix(point(Chest),point(Head),.86f),.123f);
    capsule(Head,point(Head)+glm::vec3(0,.18f,0),.085f);
    const std::array<std::array<Part,3>,4> limbs{{
        {RightArm,RightForearm,RightForearm}, {LeftArm,LeftForearm,LeftForearm},
        {RightThigh,RightShin,RightFoot}, {LeftThigh,LeftShin,LeftFoot}
    }};
    const auto endpoint = [&](Part part) {
        const int node = hierarchy.nodes[part];
        for (std::size_t i = node+1; i < reference.size(); ++i)
            if (hierarchy.parents[i] == node) return position(reference[i]);
        throw std::invalid_argument("Forearm has no wrist node");
    };
    const auto connect = [&](Part a, Part b, bool hinge, glm::vec3 axis, btVector3 limits) {
        int parent=hierarchy.parents[hierarchy.nodes[b]];
        while (parent>=0 && parent!=hierarchy.nodes[a]) parent=hierarchy.parents[parent];
        if (parent<0) throw std::invalid_argument("Physical joint does not follow the bone hierarchy");
        const auto aCom = body(a,reference[hierarchy.nodes[a]]);
        const auto bCom = body(b,reference[hierarchy.nodes[b]]);
        auto frame = bCom;
        frame.setOrigin(bullet(point(b)));
        frame.setRotation(shortestArcQuat(hinge ? btVector3(0,0,1) : btVector3(1,0,0),
                                         bullet(unit(axis,{0,0,1}))));
        connections.push_back({a,b,hinge,aCom.inverse()*frame,bCom.inverse()*frame,limits});
    };
    connect(Pelvis,Chest,false,point(Head)-point(Chest),{.55f,.55f,.38f});
    connect(Chest,Head,false,{0,1,0},{.55f,.55f,.48f});
    for (std::size_t i=0; i<limbs.size(); ++i) {
        const auto [upper,lower,foot] = limbs[i];
        const bool arm = i<2;
        const auto lowerEnd = arm ? endpoint(lower) : point(foot);
        capsule(upper,point(lower),arm ? .052f : .069f);
        capsule(lower,lowerEnd,arm ? .044f : .056f);
        connect(arm ? Chest : Pelvis,upper,false,point(lower)-point(upper),
                upper==RightArm ? btVector3(2.18f,2.12f,1.15f) :
                arm ? btVector3(1.65f,1.55f,1.15f) : btVector3(.85f,.88f,.60f));
        const auto upperAxis = point(lower)-point(upper);
        const auto lowerAxis = lowerEnd-point(lower);
        const auto bend = glm::cross(upperAxis,lowerAxis);
        connect(upper,lower,true,unit(bend,{0,0,1}),arm ? btVector3(-1.7f,1.2f,0) : btVector3(-1.7f,.8f,0));
        if (arm) continue;
        const int toe = hierarchy.toes[i-2];
        const auto heel = point(foot);
        const auto tip = toe >= 0 ? position(reference.at(toe)) : heel + glm::vec3(.12f,-.04f,0);
        const auto forward = unit(glm::vec3(tip.x-heel.x,0,tip.z-heel.z),{1,0,0});
        auto center = heel + forward * .066f;
        center.y = std::min(tip.y,heel.y-.045f) + .016f;
        dimensions[foot] = {.119f,.034f,.052f};
        install(foot,btTransform(shortestArcQuat({1,0,0},bullet(forward)),bullet(center)));
        connect(lower,foot,false,forward,{.55f,.46f,.46f});
    }
}

btTransform SkeletonPhysicsMapper::body(Part part, const glm::mat4& boneWorld) const {
    return rigid(boneWorld) * boneToBody[part];
}

glm::mat4 SkeletonPhysicsMapper::bone(Part part, const btTransform& com) const {
    return matrix(com) * bodyToBone[part];
}

Matrices SkeletonPhysicsMapper::renderPose(const Matrices& animatedLocal,
                                            const std::array<btTransform,PartCount>& bodies) const {
    if (animatedLocal.size() != hierarchy.parents.size()) throw std::invalid_argument("Invalid local pose size");
    std::vector<int> indices(animatedLocal.size(),-1);
    for (int i=0;i<PartCount;++i) indices[hierarchy.nodes[i]]=i;
    Matrices result(animatedLocal.size());
    for (std::size_t i=0; i<result.size(); ++i) {
        if (indices[i]>=0) {
            result[i]=bone(static_cast<Part>(indices[i]),bodies[indices[i]]);
            continue;
        }
        const int parent=hierarchy.parents[i];
        result[i]=parent<0 ? animatedLocal[i] : result[parent]*animatedLocal[i];
    }
    return result;
}

std::unique_ptr<btCollisionShape> SkeletonPhysicsMapper::shape(Part part) const {
    const auto& size = dimensions[part];
    if (part == RightFoot || part == LeftFoot) return std::make_unique<btBoxShape>(size);
    return std::make_unique<btCapsuleShape>(size.x(),size.y());
}

const StyleSettings& styleSettings(Style style) {
    static constexpr std::array<StyleSettings,3> values{{
        {.85f,.42f,.065f,.13f,1.f},
        {.72f,.52f,.095f,.18f,.82f},
        {1.10f,.38f,.088f,.22f,1.f}
    }};
    return values[static_cast<unsigned>(style)];
}

void BalanceController::observe(const std::vector<Contact>& contacts, btVector3 center, btVector3 velocity) {
    const auto previousPressure=current.pressure;
    const float previousMargin=current.captureMargin;
    current = {};
    current.center = center;
    current.velocity = velocity;
    std::vector<glm::vec2> samples;
    btVector3 pressure(0,0,0);
    float load=0;
    for (const auto& contact : contacts) {
        if (contact.other != -1 || contact.normal.y() < .65f) continue;
        current.reaction += contact.normal * (contact.impulse / stepSeconds);
        if (contact.part != LeftFoot && contact.part != RightFoot) continue;
        current.grounded[contact.part == RightFoot ? 0 : 1] = true;
        samples.emplace_back(contact.point.x(),contact.point.z());
        pressure+=contact.point*contact.impulse;
        load+=contact.impulse;
    }
    current.support = hull(std::move(samples));
    current.margin = supportMargin(current.support,{center.x(),center.z()});
    const bool supported=!current.support.empty();
    supportAge=std::clamp(supportAge+(supported ? stepSeconds : -2.f*stepSeconds),0.f,.045f);
    current.supportConfidence=supportAge/.045f;
    current.pressure=load>.001f ? previousPressure.lerp(pressure/load,.18f) : previousPressure;
    current.supportHeight=current.pressure.y();
    // Linear inverted-pendulum estimate, used only to rank a reachable step.
    const float horizon=std::sqrt(std::max(.25f,center.y()-current.supportHeight)/9.81f);
    current.capture=center+btVector3(velocity.x(),0,velocity.z())*horizon;
    const float measured=supportMargin(current.support,{current.capture.x(),current.capture.z()});
    current.captureMargin=previousMargin+.11f*(std::clamp(measured,-.45f,.12f)-previousMargin);
}

Behavior PhysicalBehaviorController::update(const BalanceState& balance, bool stepping, bool torsoContact,
                                             float tilt,float angularSpeed,float poseError,Mode requested,bool ready) {
    const float speed=balance.velocity.length();
    const bool down=active==Behavior::Falling || active==Behavior::GroundContact || active==Behavior::Settling;
    const bool unsupported=balance.supportConfidence<.22f;
    const bool beyond=balance.captureMargin<-.23f && speed>.27f;
    lostTime=std::clamp(lostTime+((unsupported || beyond) ? stepSeconds : -2.f*stepSeconds),0.f,.7f);
    if (requested==Mode::Tracking) {
        active=Behavior::Alert;
        lostTime=0;
    } else if (down || requested==Mode::Free ||
             (lostTime>.12f && (tilt>.54f || balance.center.y()<.70f || speed>.84f))) {
        const bool still=torsoContact && speed<.14f && angularSpeed<1.05f;
        settledTime=still ? settledTime+stepSeconds : 0;
        active=settledTime>.16f ? Behavior::Settling : torsoContact ? Behavior::GroundContact : Behavior::Falling;
    } else if (lostTime>.095f && (tilt>.35f || beyond)) {
        active=Behavior::LosingBalance;
    } else if (stepping) {
        active=tilt>.40f || speed>.70f ? Behavior::Staggering : Behavior::Recovering;
    } else if (speed>.24f || (balance.captureMargin<-.12f && tilt>.12f)) {
        active=Behavior::Disturbed;
    } else {
        active=ready || tilt>.18f || poseError>.32f ? Behavior::Alert : Behavior::Stable;
    }
    static constexpr std::array<float,8> strengths{1.f,.96f,.85f,.91f,.70f,.28f,0,0};
    const float desired=active==Behavior::Settling ? 0.f : strengths[static_cast<unsigned>(active)];
    authority+=(desired-authority)*(1-std::exp(-(desired<authority ? 18.f : 7.f)*stepSeconds));
    return active;
}

float BalanceController::apply(btRigidBody& pelvis,const btTransform& reference,Mode mode,
                               float strength,float assist,float control,float* work) const {
    if (strength<=0 || assist<=0 || control<=0) return 0;
    const auto actual = pelvis.getCenterOfMassTransform();
    const auto velocity=pelvis.getLinearVelocity();
    const float support=current.support.empty() ? 0.f : current.supportConfidence;
    if (support==0) return 0;
    const float heightError=reference.getOrigin().y()-actual.getOrigin().y();
    const float lift=std::clamp(430.f+heightError*2100.f-velocity.y()*132.f,0.f,640.f);
    // Use planted contacts as a frame of reference. There is no horizontal
    // spring to the animation origin, including during pose tracking.
    auto horizontal=-(current.velocity*.68f+velocity*.32f)*63.f;
    horizontal.setY(0);
    horizontal=bounded(horizontal,mode==Mode::Tracking ? 95.f : 72.f);
    const float weight=support*strength*assist*control;
    const auto force=bounded((horizontal+btVector3(0,lift,0))*weight,690.f);
    auto angle = rotationVector(reference.getRotation()*actual.getRotation().inverse());
    const auto torque=bounded((angle*170.f-pelvis.getAngularVelocity()*23.f)*weight,118.f);
    pelvis.applyCentralForce(force);
    pelvis.applyTorque(torque);
    if (work) *work=(force.dot(velocity)+torque.dot(pelvis.getAngularVelocity()))*stepSeconds;
    return force.y();
}

void BalanceController::planStep(Matrices& goal, const Skeleton& skeleton, const StyleSettings& style,
                                 const std::array<btVector3,2>& ankles, float seconds, bool mayStep) {
    cooldown=std::max(0.f,cooldown-seconds);
    if (movingFoot < 0 && mayStep && cooldown<=0 && !current.support.empty()) {
        if (current.grounded[0] != current.grounded[1]) movingFoot = current.grounded[0] ? 1 : 0;
        else {
            movingFoot=(current.center-ankles[0]).length2()>(current.center-ankles[1]).length2() ? 0 : 1;
        }
        stepOrigin = ankles[movingFoot];
        auto offset = current.capture-stepOrigin;
        offset.setY(0);
        stepTarget = stepOrigin + bounded(offset,style.reach);
        stepAge = 0;
    }
    if (movingFoot>=0) stepAge+=seconds;
    const float t = std::min(1.f, stepAge/style.recoveryTime);
    for (int side=0;side<2;++side) {
        const int hip=skeleton.nodes[side==0 ? RightThigh : LeftThigh];
        const int knee=skeleton.nodes[side==0 ? RightShin : LeftShin];
        const int ankle=skeleton.nodes[side==0 ? RightFoot : LeftFoot];
        const auto a=position(goal[hip]), b=position(goal[knee]), c=position(goal[ankle]);
        const auto desired=side==movingFoot ? stepOrigin.lerp(stepTarget,t*t*(3-2*t)) : bullet(c)+stance[side];
        glm::vec3 target=glmVector(desired);
        target.y=c.y+(side==movingFoot ? std::sin(t*SIMD_PI)*style.stepHeight : 0.f);
        if (glm::distance(c,target)<.001f) continue;
        const auto axis=unit(target-a,{0,-1,0});
        const float upper=glm::length(b-a), lower=glm::length(c-b);
        if (std::min(upper,lower)<.002f) continue;
        const float span=std::clamp(glm::distance(a,target),std::abs(upper-lower)+.001f,upper+lower-.001f);
        const float along=(upper*upper+span*span-lower*lower)/(2*span);
        const auto pole=unit((b-a)-axis*glm::dot(b-a,axis),{1,0,0});
        const auto bent=a+axis*along+pole*std::sqrt(std::max(0.f,upper*upper-along*along));
        goal[hip]=rotateAbout(goal[hip],a,turn(b-a,bent-a));
        goal[knee]=glm::translate(glm::mat4(1),bent-b)*rotateAbout(goal[knee],b,turn(c-b,a+axis*span-bent));
        goal[ankle][3]=glm::vec4(a+axis*span,1);
        if (side==movingFoot && t>=1.f && (current.grounded[side] || stepAge>style.recoveryTime+.13f)) {
            const auto difference=ankles[side]-bullet(c);
            stance[side]=bounded({difference.x(),0,difference.z()},style.reach);
        }
    }
    if (movingFoot>=0 && t>=1.f &&
        (current.grounded[movingFoot] || stepAge>style.recoveryTime+.13f)) {
        movingFoot=-1;
        cooldown=.23f;
    }
}

btQuaternion PhysicalAnimationController::target(const JointDefinition& joint, const btTransform& goalA,
                                                  const btTransform& goalB) {
    return ((goalB*joint.childFrame).getRotation().inverse() *
           (goalA*joint.parentFrame).getRotation()).normalized();
}

float PhysicalAnimationController::track(const JointDefinition& joint,btRigidBody& a,btRigidBody& b,
                                         const btQuaternion& targetRotation,float strength,float damping,float seconds,
                                         bool* limited,btVector3 weightTorque,float aim) {
    if (strength<=.001f) return 0;
    const auto frameA = a.getCenterOfMassTransform()*joint.parentFrame;
    const auto frameB = b.getCenterOfMassTransform()*joint.childFrame;
    const auto relative = frameB.getRotation().inverse()*frameA.getRotation();
    auto q=(targetRotation*relative.inverse()).normalized();
    const auto relativeSpeed=a.getAngularVelocity()-b.getAngularVelocity();
    auto speed=relativeSpeed;
    if (joint.hinge) {
        const auto axis = frameB.getBasis().getColumn(2);
        q=btQuaternion(0,0,q.z(),q.w());
        q=q.length2()>1e-8f ? q.normalized() : btQuaternion::getIdentity();
        speed = axis*speed.dot(axis);
        weightTorque = axis*weightTorque.dot(axis);
    }
    const auto error=frameB.getBasis()*rotationVector(q);
    const float leverage = joint.child == Head || joint.child == RightForearm || joint.child == LeftForearm ? .42f :
                           joint.child == Chest || joint.parent == Pelvis ? 1.65f : 1.f;
    const auto commanded=(bounded(error,.75f)*65.f-speed*(6.5f*damping))*strength+weightTorque/leverage;
    const float limit=36.f+42.f*aim;
    if (limited) *limited=commanded.length2()>limit*limit;
    auto impulse=bounded(commanded,limit)*leverage*seconds;
    const auto inertia=a.getInvInertiaTensorWorld()+b.getInvInertiaTensorWorld();
    // The quadratic term is the kinetic energy created by the equal and opposite impulse itself.
    const float linear=impulse.dot(relativeSpeed);
    const float quadratic=.5f*impulse.dot(inertia*impulse);
    const float budget=(.23f+.11f*aim)*leverage;
    if (linear+quadratic>budget) {
        if (limited) *limited=true;
        const float scale=quadratic>1e-8f ?
            (2*budget)/(linear+std::sqrt(linear*linear+4*quadratic*budget)) : budget/linear;
        impulse*=scale;
    }
    a.applyTorqueImpulse(impulse);
    b.applyTorqueImpulse(-impulse);
    return impulse.dot(relativeSpeed)+.5f*impulse.dot(inertia*impulse);
}

PhysicalCharacter::Body::Body(float mass, std::unique_ptr<btCollisionShape> collision, const btTransform& initial)
    : shape(std::move(collision)), rigid(bodyInfo(mass,shape.get())), previous(initial) {
    rigid.setCenterOfMassTransform(initial);
    rigid.setDamping(.17f,.30f);
    rigid.setFriction(.73f);
    rigid.setRestitution(.04f);
    rigid.setActivationState(DISABLE_DEACTIVATION);
}

PhysicalCharacter::PhysicalCharacter(SkeletonPhysicsMapper mapper, const Matrices& startingGoal,
                                     const Matrices& priorGoal, Settings settings)
    : controls(settings), mapping(std::move(mapper)), targetWorld(startingGoal) {
    if (startingGoal.size() != mapping.skeleton().parents.size() || priorGoal.size() != startingGoal.size())
        throw std::invalid_argument("Initialization poses must match skeleton");
    world.setGravity({0,-9.81f,0});
    world.getSolverInfo().m_numIterations=26;
    world.getSolverInfo().m_splitImpulse=true;
    world.getSolverInfo().m_splitImpulsePenetrationThreshold=settings.legacyContact ? -.012f : -.002f;
    floor.setUserIndex(-1);
    floor.setFriction(.88f);
    floor.setCenterOfMassTransform(btTransform(btQuaternion::getIdentity(),{0,-.12f,0}));
    world.addRigidBody(&floor,groundGroup,bodyGroup);
    const auto& indices = mapping.skeleton().nodes;
    for (int i=0; i<PartCount; ++i) {
        const auto part = static_cast<Part>(i);
        const int node = indices[i];
        const auto current = mapping.body(part,startingGoal[node]);
        const auto previous = mapping.body(part,priorGoal[node]);
        bodies[i]=std::make_unique<Body>(masses[i],mapping.shape(part),current);
        auto& rigid = bodies[i]->rigid;
        rigid.setUserIndex(i);
        if (settings.footCcd && (part==RightFoot || part==LeftFoot)) {
            rigid.setCcdMotionThreshold(.014f);
            rigid.setCcdSweptSphereRadius(.028f);
        }
        rigid.setLinearVelocity((current.getOrigin()-previous.getOrigin())/stepSeconds);
        rigid.setAngularVelocity(rotationVector(current.getRotation()*previous.getRotation().inverse())/stepSeconds);
        world.addRigidBody(&rigid,bodyGroup,groundGroup | (controls.selfCollision ? bodyGroup : 0));
    }
    for (const auto& joint : mapping.joints()) {
        auto& a=bodies[joint.parent]->rigid;
        auto& b=bodies[joint.child]->rigid;
        if (joint.hinge) {
            auto hinge=std::make_unique<btHingeConstraint>(a,b,joint.parentFrame,joint.childFrame,true);
            hinge->setLimit(joint.limits.x(),joint.limits.y(),.9f,.28f,.95f);
            constraints.push_back(std::move(hinge));
        } else {
            auto cone=std::make_unique<btConeTwistConstraint>(a,b,joint.parentFrame,joint.childFrame);
            cone->setLimit(joint.limits.x(),joint.limits.y(),joint.limits.z(),.9f,.28f,.95f);
            constraints.push_back(std::move(cone));
        }
        world.addConstraint(constraints.back().get(),true);
    }
    world.performDiscreteCollisionDetection();
    observe();
}

PhysicalCharacter::~PhysicalCharacter() {
    for (auto& constraint : constraints) world.removeConstraint(constraint.get());
    for (auto& body : bodies) world.removeRigidBody(&body->rigid);
    world.removeRigidBody(&floor);
}

void PhysicalCharacter::setSelfCollision(bool enabled) {
    if (controls.selfCollision == enabled) return;
    controls.selfCollision = enabled;
    for (auto& constraint : constraints) world.removeConstraint(constraint.get());
    for (auto& body : bodies) {
        world.removeRigidBody(&body->rigid);
        world.addRigidBody(&body->rigid,bodyGroup,groundGroup | (enabled ? bodyGroup : 0));
    }
    for (auto& constraint : constraints) world.addConstraint(constraint.get(),true);
    world.performDiscreteCollisionDetection();
    observe();
}

void PhysicalCharacter::disturb(Part part, btVector3 impulse, btVector3 offset) {
    auto& rigid=bodies[part]->rigid;
    impulse=bounded(impulse,80.f);
    offset=bounded(offset,.5f);
    const auto torque=offset.cross(impulse);
    externalWork+=impulse.dot(rigid.getVelocityInLocalPoint(offset))+
        .5f*(rigid.getInvMass()*impulse.length2()+torque.dot(rigid.getInvInertiaTensorWorld()*torque));
    rigid.applyImpulse(impulse,offset);
}

// 每個固定子步先更新接觸與關節目標，求解後才取出剛體姿勢供渲染。
void PhysicalCharacter::tick(const Matrices& goal,Mode requested,Style style,Intent intent) {
    const auto& indices = mapping.skeleton().nodes;
    const auto& tuning = styleSettings(style);
    targetWorld = goal;
    const auto& chest=bodies[Chest]->rigid;
    const auto chestGoal=mapping.body(Chest,goal[indices[Chest]]);
    const float tilt=std::acos(std::clamp(chestGoal.getBasis().getColumn(1).dot(
                         chest.getCenterOfMassTransform().getBasis().getColumn(1)),-1.f,1.f));
    const bool torsoContact=std::any_of(points.begin(),points.end(),[](const auto& contact) {
        return contact.other<0 && (contact.part==Chest || contact.part==Pelvis) && contact.distance<.004f;
    });
    const auto behavior=behaviorController.update(balance(),balanceController.stepping(),torsoContact,
                                                    tilt,chest.getAngularVelocity().length(),poseError,requested,intent.ready);
    currentMode=requested==Mode::Tracking ? Mode::Tracking :
        behavior>=Behavior::Falling ? Mode::Free :
        behavior>=Behavior::Disturbed ? Mode::Recovering : Mode::Balancing;
    if (currentMode==Mode::Balancing || currentMode==Mode::Recovering) {
        const std::array<btVector3,2> ankles{{
            bullet(position(mapping.bone(RightFoot,bodies[RightFoot]->rigid.getCenterOfMassTransform()))),
            bullet(position(mapping.bone(LeftFoot,bodies[LeftFoot]->rigid.getCenterOfMassTransform())))
        }};
        const bool mayStep=requested==Mode::Recovering || (behavior>=Behavior::Disturbed && behavior<Behavior::LosingBalance);
        balanceController.planStep(targetWorld,mapping.skeleton(),tuning,ankles,stepSeconds,mayStep);
        if (behavior>=Behavior::Disturbed) {
            const auto travel=glmVector(balance().velocity);
            const float sway=std::clamp(travel.z*.48f,-.39f,.39f);
            const float reach=std::clamp(travel.x*.37f,-.36f,.36f);
            for (const auto arm : {RightArm,LeftArm}) {
                const int upper=indices[arm], lower=indices[arm==RightArm ? RightForearm : LeftForearm];
                const auto armSwing=glm::angleAxis(reach+(arm==RightArm ? sway : -sway),glm::vec3(0,0,1));
                const auto pivot=position(targetWorld[upper]);
                targetWorld[upper]=rotateAbout(targetWorld[upper],pivot,armSwing);
                targetWorld[lower]=rotateAbout(targetWorld[lower],pivot,armSwing);
            }
        }
    }
    const bool protecting=intent.protect && (behavior==Behavior::LosingBalance || behavior==Behavior::Falling) &&
                          balance().velocity.y()<-.18f && balance().center.y()<1.02f;
    const float elbowHeight=bodies[LeftForearm]->rigid.getCenterOfMassPosition().y();
    const float requestedBrace=protecting ? std::clamp((elbowHeight-.11f)/.23f,0.f,1.f) : 0.f;
    braceAuthority+=(requestedBrace-braceAuthority)*(1.f-std::exp(-(requestedBrace<braceAuthority ? 32.f : 14.f)*stepSeconds));
    if (braceAuthority>.001f) {
        const float sway=std::clamp(balance().velocity.x()*.38f,-.55f,.55f);
        const int shoulder=indices[LeftArm], elbow=indices[LeftForearm];
        const auto torsoLean=std::clamp((1.02f-balance().center.y())*.95f,0.f,.43f);
        const auto move=glm::angleAxis(sway*braceAuthority,glm::vec3(0,0,1))*
                        glm::angleAxis(torsoLean*braceAuthority,glm::vec3(1,0,0));
        const auto pivot=position(targetWorld[shoulder]);
        targetWorld[shoulder]=rotateAbout(targetWorld[shoulder],pivot,move);
        targetWorld[elbow]=rotateAbout(targetWorld[elbow],pivot,move);
    }
    const auto oldVelocity=linearVelocity(Pelvis), oldAngular=angularVelocity(Pelvis);
    if (friction!=controls.friction) {
        friction=controls.friction;
        for (auto& body : bodies) body->rigid.setFriction(std::clamp(friction,.20f,1.15f));
    }
    for (auto& body : bodies) body->previous=body->rigid.getCenterOfMassTransform();
    std::array<btTransform,PartCount> goals;
    for (int i=0; i<PartCount; ++i)
        goals[i]=mapping.body(static_cast<Part>(i),targetWorld[indices[i]]);
    const float drive=behaviorController.drive();
    const float jointStrength=std::clamp(controls.jointStrength,0.f,2.f)*drive;
    motorWork=0;
    motorLimits=0;
    float errorSum=0;
    for (const auto& joint : mapping.joints()) {
        auto targetRotation=PhysicalAnimationController::target(joint,goals[joint.parent],goals[joint.child]);
        const auto measured=PhysicalAnimationController::target(joint,bodies[joint.parent]->previous,bodies[joint.child]->previous);
        const bool brace=joint.child==LeftArm || joint.child==LeftForearm;
        const bool aimingJoint=joint.child==RightArm || joint.child==RightForearm;
        const float aim=aimingJoint ? intent.extendedAim : 0.f;
        if (joint.child==RightArm && aim>.001f && currentMode!=Mode::Free) {
            const auto& upper=bodies[RightArm]->previous;
            const auto shoulder=(upper*joint.childFrame).getOrigin();
            const auto elbow=bullet(position(mapping.bone(RightForearm,bodies[RightForearm]->previous)));
            const btVector3 direction(std::cos(intent.aimElevation),std::sin(intent.aimElevation),0);
            if ((elbow-shoulder).length2()>1e-6f) {
                // Aim the physical upper-arm axis without fighting the draw clip's axial roll.
                const auto swing=shortestArcQuat((elbow-shoulder).normalized(),direction);
                const btTransform aimed(swing*upper.getRotation(),upper.getOrigin());
                const auto towardPointer=PhysicalAnimationController::target(joint,bodies[joint.parent]->previous,aimed);
                targetRotation=targetRotation.slerp(towardPointer,aim).normalized();
            }
        }
        errorSum+=rotationVector(targetRotation*measured.inverse()).length2();
        const float aimStrength=1.f+1.35f*aim;
        const float strength=brace ? std::max(jointStrength,.24f*braceAuthority) : jointStrength*aimStrength;
        btVector3 weightTorque(0,0,0);
        if (aim>.001f && currentMode!=Mode::Free) {
            const auto pivot=(bodies[joint.child]->previous*joint.childFrame).getOrigin();
            const auto gravity=world.getGravity();
            weightTorque=(bodies[joint.child]->previous.getOrigin()-pivot).cross(gravity*masses[joint.child]);
            if (joint.child==RightArm)
                weightTorque+=(bodies[RightForearm]->previous.getOrigin()-pivot).cross(gravity*masses[RightForearm]);
            weightTorque*=aim*drive;
        }
        bool limited=false;
        motorWork+=PhysicalAnimationController::track(joint,bodies[joint.parent]->rigid,bodies[joint.child]->rigid,
                targetRotation,strength,std::clamp(controls.jointDamping*(1.f-.53f*aim),.35f,2.f),
                stepSeconds,&limited,weightTorque,aim);
        motorLimits+=limited;
    }
    poseError=std::sqrt(errorSum/float(mapping.joints().size()));
    assistWork=0;
    const float supportDrive=currentMode==Mode::Free ? drive*drive : drive;
    assist=balanceController.apply(bodies[Pelvis]->rigid,goals[Pelvis],currentMode,
                std::clamp(controls.balanceStrength,0.f,2.f),std::clamp(controls.pelvisAssist,0.f,1.25f),
                supportDrive,&assistWork);
    world.stepSimulation(stepSeconds,0);
    observe();
    velocityChange=(linearVelocity(Pelvis)-oldVelocity).length();
    angularChange=(angularVelocity(Pelvis)-oldAngular).length();
}

void PhysicalCharacter::observe() {
    points.clear();
    for (int i=0; i<dispatcher.getNumManifolds(); ++i) {
        const auto* manifold = dispatcher.getManifoldByIndexInternal(i);
        int a=manifold->getBody0()->getUserIndex(), b=manifold->getBody1()->getUserIndex();
        const bool swap=a<0;
        if (swap) std::swap(a,b);
        for (int j=0; j<manifold->getNumContacts(); ++j) {
            const auto& contact=manifold->getContactPoint(j);
            if (contact.getDistance() > .008f) continue;
            points.push_back({swap ? contact.getPositionWorldOnA() : contact.getPositionWorldOnB(),
                              swap ? -contact.m_normalWorldOnB : contact.m_normalWorldOnB,
                              contact.getAppliedImpulse(),contact.getDistance(),a,b});
        }
    }
    btVector3 center(0,0,0), velocity(0,0,0);
    float total=0;
    for (int i=0; i<PartCount; ++i) {
        center+=bodies[i]->rigid.getCenterOfMassPosition()*masses[i];
        velocity+=bodies[i]->rigid.getLinearVelocity()*masses[i];
        total+=masses[i];
    }
    balanceController.observe(points,center/total,velocity/total);
}

std::array<btTransform,PartCount> PhysicalCharacter::transforms(float interpolation) const {
    std::array<btTransform,PartCount> result;
    for (int i=0; i<PartCount; ++i) {
        const auto& body=*bodies[i];
        const auto& actual=body.rigid.getCenterOfMassTransform();
        result[i]=btTransform(body.previous.getRotation().slerp(actual.getRotation(),interpolation),
                              body.previous.getOrigin().lerp(actual.getOrigin(),interpolation));
    }
    return result;
}

btVector3 PhysicalCharacter::linearVelocity(Part part) const { return bodies[part]->rigid.getLinearVelocity(); }
btVector3 PhysicalCharacter::angularVelocity(Part part) const { return bodies[part]->rigid.getAngularVelocity(); }

void PhysicalCharacter::debugDraw(btIDebugDraw& drawing) {
    world.setDebugDrawer(&drawing);
    world.debugDrawWorld();
    world.setDebugDrawer(nullptr);
}

Metrics PhysicalCharacter::metrics(const Matrices& rendered, const std::array<btTransform,PartCount>& shown) const {
    Metrics result;
    float sum=0;
    const auto& indices=mapping.skeleton().nodes;
    for (const auto& joint : mapping.joints()) {
        const auto a=shown[joint.parent]*joint.parentFrame.getOrigin();
        const auto b=shown[joint.child]*joint.childFrame.getOrigin();
        const float anchor=(a-b).length();
        if (anchor>result.anchorMax) {
            result.anchorMax=anchor;
            result.worstJoint=joint.child;
        }
        const int x=indices[joint.parent], y=indices[joint.child];
        const float rest=glm::distance(position(mapping.referencePose()[x]),position(mapping.referencePose()[y]));
        const float length=glm::distance(position(rendered[x]),position(rendered[y]));
        result.lengthMax=std::max(result.lengthMax,std::abs(length-rest));
        const auto qa=mapping.body(joint.parent,targetWorld[x]);
        const auto qb=mapping.body(joint.child,targetWorld[y]);
        const auto targetRotation=PhysicalAnimationController::target(joint,qa,qb);
        const auto actual=PhysicalAnimationController::target(joint,shown[joint.parent],shown[joint.child]);
        sum+=rotationVector(targetRotation*actual.inverse()).length2();
    }
    result.trackingRms=std::sqrt(sum/float(mapping.joints().size()));
    for (int i=0; i<PartCount; ++i) {
        const auto part=static_cast<Part>(i);
        const auto reconstructed=mapping.body(part,rendered[indices[i]]);
        result.renderMax=std::max(result.renderMax,(reconstructed.getOrigin()-shown[i].getOrigin()).length());
        result.angularSpeedMax=std::max(result.angularSpeedMax,angularVelocity(part).length());
        result.linearSpeedMax=std::max(result.linearSpeedMax,linearVelocity(part).length());
        const auto& body=bodies[i]->rigid;
        const auto angle=body.getCenterOfMassTransform().getBasis().transpose()*body.getAngularVelocity();
        const auto inertia=body.getLocalInertia();
        result.kinetic+=.5f*(masses[i]*body.getLinearVelocity().length2()+angle.dot(inertia*angle));
        result.potential+=masses[i]*9.81f*body.getCenterOfMassPosition().y();
    }
    for (const auto& contact : points) {
        if (contact.other < 0) {
            ++result.groundContacts;
            if (-contact.distance>result.groundPenetration) {
                result.groundPenetration=-contact.distance;
                result.deepestPart=contact.part;
            }
        } else {
            ++result.selfContacts;
            result.penetration=std::max(result.penetration,-contact.distance);
        }
    }
    result.assist=assist;
    result.assistWork=assistWork;
    result.motorWork=motorWork;
    result.externalWork=externalWork;
    result.velocityChange=velocityChange;
    result.angularChange=angularChange;
    result.motorLimits=motorLimits;
    return result;
}

void Clock::advance(float seconds, const std::function<void()>& tick, float playback) {
    if (paused || speed <= 0) return;
    const float active=std::clamp(seconds,0.f,.05f);
    const float held=std::min(active,freeze);
    freeze-=held;
    if (active<=held) return;
    remainder+=(active-held)*speed*playback;
    interpolate=true;
    while (remainder >= stepSeconds) {
        tick();
        remainder-=stepSeconds;
    }
}

void Clock::hitStop(float seconds) { freeze=std::max(freeze,std::clamp(seconds,0.f,.2f)); }

void Clock::singleStep(const std::function<void()>& tick) {
    if (!paused) return;
    tick();
    interpolate=false;
    remainder=0;
}

} // namespace physical
