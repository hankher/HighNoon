#pragma once
#include "LiveModel.h"
#include <btBulletDynamicsCommon.h>

class LivePhysics {
public:
    struct Body {
        std::unique_ptr<btCollisionShape> shape;
        std::unique_ptr<btRigidBody> rigid;
        int node=-1;
        glm::mat4 local{1};
        btTransform previous=btTransform::getIdentity();
        btTransform displayed=btTransform::getIdentity();
    };
    using Bodies=std::vector<std::unique_ptr<Body>>;
    using Joints=std::vector<std::unique_ptr<btConeTwistConstraint>>;

    LivePhysics();
    ~LivePhysics();
    void step(float seconds);
    void clear(Bodies& bodies,Joints& joints);
    Body& capsule(Bodies& bodies,int node,glm::vec3 start,glm::vec3 end,float radius,
                  float mass,const glm::mat4& pose);
    Body& prop(Bodies& bodies,const glm::mat4& pose,glm::vec3 halfSize,float mass,glm::vec3 velocity);
    void joint(Joints& joints,Body& a,Body& b,glm::vec3 socket,glm::vec3 limits);
    static glm::mat4 pose(const Body& body);
    static void motor(btConeTwistConstraint& joint,float strength,const btQuaternion& target=btQuaternion::getIdentity());
    static void velocity(Body& body,glm::vec3 linear,glm::vec3 angular);
    static glm::vec3 velocity(const Body& body);
    static void attenuateHorizontal(Body& body,float direction,float scale);
    static void impulse(Body& body,glm::vec3 force,glm::vec3 point);
    static void dampSupported(Body& body,float dt);
    static void steerPoint(Body& body,glm::vec3 point,glm::vec3 target,float stiffness,float limit,float dt);
    bool grounded(const Body& body) const;
    const btCollisionDispatcher& collisionDispatcher() const { return dispatcher; }
    void debugDraw(btIDebugDraw& drawing);
private:
    btDefaultCollisionConfiguration config;
    btCollisionDispatcher dispatcher{&config};
    btDbvtBroadphase broadphase;
    btSequentialImpulseConstraintSolver solver;
    btDiscreteDynamicsWorld world{&dispatcher,&broadphase,&solver,&config};
    btStaticPlaneShape plane{{0,1,0},0};
    btRigidBody ground{0,nullptr,&plane};
    float remainder=0;
    Body& add(Bodies& bodies,int node,std::unique_ptr<btCollisionShape> shape,
              float mass,const btTransform& location,const glm::mat4& pose,short group);
};
