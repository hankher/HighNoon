#include "LivePhysics.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>

namespace {
btVector3 bt(glm::vec3 v) { return {v.x,v.y,v.z}; }
glm::mat4 matrix(const btTransform& transform) {
    glm::mat4 result(1);
    transform.getOpenGLMatrix(glm::value_ptr(result));
    return result;
}
}

LivePhysics::LivePhysics() {
    world.setGravity({0,-9.81f,0});
    world.getSolverInfo().m_numIterations=26;
    world.getSolverInfo().m_splitImpulse=true;
    world.getSolverInfo().m_splitImpulsePenetrationThreshold=-.012f;
    ground.setFriction(.82f);
    world.addRigidBody(&ground,1,2|4);
}
LivePhysics::~LivePhysics() { world.removeRigidBody(&ground); }

void LivePhysics::step(float seconds) {
    if (seconds<=0) return;
    constexpr float interval=1.f/180;
    remainder+=std::min(seconds,.05f);
    const auto& objects=world.getCollisionObjectArray();
    const auto visit=[&](auto apply) {
        for (int i=0;i<objects.size();++i)
            if (auto* body=static_cast<Body*>(objects[i]->getUserPointer())) apply(*body);
    };
    while (remainder>=interval) {
        visit([](Body& body) { body.previous=body.rigid->getCenterOfMassTransform(); });
        world.stepSimulation(interval,0);
        remainder-=interval;
    }
    const float alpha=remainder/interval;
    visit([&](Body& body) {
        const auto& actual=body.rigid->getCenterOfMassTransform();
        body.displayed.setOrigin(body.previous.getOrigin().lerp(actual.getOrigin(),alpha));
        body.displayed.setRotation(body.previous.getRotation().slerp(actual.getRotation(),alpha).normalized());
    });
}
void LivePhysics::clear(Bodies& bodies,Joints& joints) {
    for (auto& joint:joints) world.removeConstraint(joint.get());
    joints.clear();
    for (auto& body:bodies) world.removeRigidBody(body->rigid.get());
    bodies.clear();
}
LivePhysics::Body& LivePhysics::add(Bodies& bodies,int node,std::unique_ptr<btCollisionShape> shape,
                                    float mass,const btTransform& location,const glm::mat4& initial,short group) {
    auto body=std::make_unique<Body>();
    body->node=node;
    body->shape=std::move(shape);
    body->local=glm::inverse(matrix(location))*initial;
    btVector3 inertia(0,0,0);
    body->shape->calculateLocalInertia(mass,inertia);
    body->rigid=std::make_unique<btRigidBody>(mass,nullptr,body->shape.get(),inertia);
    body->rigid->setCenterOfMassTransform(location);
    body->rigid->setUserPointer(body.get());
    body->previous=body->displayed=location;
    body->rigid->setDamping(.19f,.47f);
    body->rigid->setFriction(.78f);
    body->rigid->setRollingFriction(.07f);
    body->rigid->setRestitution(.11f);
    body->rigid->setSleepingThresholds(.10f,.30f);
    world.addRigidBody(body->rigid.get(),group,1);
    bodies.push_back(std::move(body));
    return *bodies.back();
}
LivePhysics::Body& LivePhysics::capsule(Bodies& bodies,int node,glm::vec3 start,glm::vec3 end,
                                        float radius,float mass,const glm::mat4& pose) {
    const glm::vec3 axis=end-start;
    const float length=glm::length(axis);
    btTransform location(shortestArcQuat(btVector3(0,1,0),bt(axis/std::max(.0001f,length))),
                         bt((start+end)*.5f));
    return add(bodies,node,std::make_unique<btCapsuleShape>(radius,std::max(.02f,length*.84f-2*radius)),
               mass,location,pose,2);
}
LivePhysics::Body& LivePhysics::prop(Bodies& bodies,const glm::mat4& pose,glm::vec3 halfSize,float mass,
                                     glm::vec3 velocity) {
    const auto axis=[&](int i) { return glm::normalize(glm::vec3(pose[i])); };
    const auto q=glm::quat_cast(glm::mat3(axis(0),axis(1),axis(2)));
    btTransform origin(btQuaternion(q.x,q.y,q.z,q.w),bt(glm::vec3(pose[3])));
    auto& body=add(bodies,-1,std::make_unique<btBoxShape>(bt(halfSize)),mass,origin,pose,4);
    body.rigid->setLinearVelocity(bt(velocity));
    body.rigid->setAngularVelocity({3.2f,1.1f,2.4f});
    body.rigid->setCcdMotionThreshold(.022f);
    body.rigid->setCcdSweptSphereRadius(.024f);
    body.rigid->setRestitution(.22f);
    return body;
}
void LivePhysics::joint(Joints& joints,Body& a,Body& b,glm::vec3 socket,glm::vec3 limits) {
    btTransform worldFrame=b.rigid->getCenterOfMassTransform();
    worldFrame.setOrigin(bt(socket));
    // Cone-twist uses local X as the twist axis. Align that axis along the limb.
    worldFrame.setRotation(worldFrame.getRotation()*btQuaternion(btVector3(0,0,1),SIMD_HALF_PI));
    auto constraint=std::make_unique<btConeTwistConstraint>(
        *a.rigid,*b.rigid,a.rigid->getCenterOfMassTransform().inverse()*worldFrame,
        b.rigid->getCenterOfMassTransform().inverse()*worldFrame);
    constraint->setLimit(limits.x,limits.y,limits.z,.89f,.34f,.95f);
    constraint->setDamping(.22f);
    world.addConstraint(constraint.get(),true);
    joints.push_back(std::move(constraint));
}
glm::mat4 LivePhysics::pose(const Body& body) { return matrix(body.displayed)*body.local; }
void LivePhysics::impulse(Body& body,glm::vec3 force,glm::vec3 point) {
    body.rigid->activate();
    body.rigid->applyImpulse(bt(force),bt(point)-body.rigid->getCenterOfMassPosition());
}
void LivePhysics::motor(btConeTwistConstraint& joint,float strength,const btQuaternion& target) {
    joint.enableMotor(strength>.02f);
    if (strength<=.02f) return;
    joint.setMaxMotorImpulse(strength);
    joint.setMotorTargetInConstraintSpace(target);
}
void LivePhysics::velocity(Body& body,glm::vec3 linear,glm::vec3 angular) {
    body.rigid->setLinearVelocity(bt(linear));
    body.rigid->setAngularVelocity(bt(angular));
}
glm::vec3 LivePhysics::velocity(const Body& body) {
    const auto v=body.rigid->getLinearVelocity();
    return {v.x(),v.y(),v.z()};
}
void LivePhysics::attenuateHorizontal(Body& body,float direction,float scale) {
    auto v=body.rigid->getLinearVelocity();
    if (v.x()*direction<=0) return;
    v.setX(v.x()*scale);
    body.rigid->setLinearVelocity(v);
}
void LivePhysics::steerPoint(Body& body,glm::vec3 point,glm::vec3 target,float stiffness,float limit,float dt) {
    if (dt<=0) return;
    const auto relative=bt(point)-body.rigid->getCenterOfMassPosition();
    const auto velocityAtPoint=body.rigid->getVelocityInLocalPoint(relative);
    auto force=bt(target-point)*stiffness-velocityAtPoint*(.65f*std::sqrt(stiffness));
    const float strength=force.length();
    if (strength>limit) force*=limit/strength;
    body.rigid->applyImpulse(force*dt,relative);
}
void LivePhysics::dampSupported(Body& body,float dt) {
    auto angular=body.rigid->getAngularVelocity();
    const float speed=angular.length();
    const float rest=1-std::clamp(speed/2.8f,0.f,1.f);
    body.rigid->setAngularVelocity(angular*std::exp(-8.f*rest*dt));
}
bool LivePhysics::grounded(const Body& body) const {
    for (int i=0;i<dispatcher.getNumManifolds();++i) {
        const auto* m=dispatcher.getManifoldByIndexInternal(i);
        if (m->getBody0()!=body.rigid.get() && m->getBody1()!=body.rigid.get()) continue;
        for (int j=0;j<m->getNumContacts();++j)
            if (m->getContactPoint(j).getDistance()<.012f) return true;
    }
    return false;
}

void LivePhysics::debugDraw(btIDebugDraw& drawing) {
    world.setDebugDrawer(&drawing);
    world.debugDrawWorld();
    world.setDebugDrawer(nullptr);
}
