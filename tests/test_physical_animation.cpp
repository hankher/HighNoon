#include "physics/PhysicalAnimation.h"

#include <glm/gtc/matrix_transform.hpp>
#include <cassert>
#include <cmath>
#include <iostream>
#include <memory>

using namespace physical;

namespace {

struct Fixture {
    Skeleton skeleton;
    Matrices world;
    Fixture() {
        skeleton.parents={-1,Pelvis,Chest,Chest,RightArm,Chest,LeftArm,
                          Pelvis,RightThigh,RightShin,Pelvis,LeftThigh,LeftShin,
                          RightForearm,LeftForearm,RightFoot,LeftFoot};
        for (int i=0;i<PartCount;++i) skeleton.nodes[i]=i;
        skeleton.toes={15,16};
        const std::vector<glm::vec3> points{
            {0,.99f,0},{0,1.32f,0},{0,1.59f,0},
            {0,1.39f,.22f},{.08f,1.14f,.30f},{0,1.39f,-.22f},{.08f,1.14f,-.30f},
            {0,.95f,.13f},{.09f,.54f,.15f},{0,.115f,.15f},
            {0,.95f,-.13f},{.09f,.54f,-.15f},{0,.115f,-.15f},
            {.18f,.96f,.30f},{.18f,.96f,-.30f},{.14f,.07f,.15f},{.14f,.07f,-.15f}
        };
        for (const auto point:points) world.push_back(glm::translate(glm::mat4(1),point));
        world[Head]=glm::scale(world[Head],{1.f,1.13f,.93f});
        for (std::size_t i=0;i<world.size();++i) {
            const int parent=skeleton.parents[i];
            skeleton.restLocal.push_back(parent<0 ? world[i] : glm::inverse(world[parent])*world[i]);
        }
    }
    std::unique_ptr<PhysicalCharacter> create() const {
        return std::make_unique<PhysicalCharacter>(SkeletonPhysicsMapper(skeleton,world),world,world);
    }
};

bool near(float a,float b,float tolerance=1e-4f) { return std::abs(a-b)<tolerance; }

void mapping(const Fixture& fixture) {
    SkeletonPhysicsMapper mapper(fixture.skeleton,fixture.world);
    std::array<btTransform,PartCount> bodies;
    for (int i=0;i<PartCount;++i) {
        const auto part=static_cast<Part>(i);
        bodies[i]=mapper.body(part,fixture.world[i]);
        const auto rebuilt=mapper.bone(part,bodies[i]);
        for (int column=0;column<4;++column)
            assert(glm::length(rebuilt[column]-fixture.world[i][column])<1e-5f);
    }
    assert(mapper.joints().size()==12);
    unsigned hinges=0;
    for (const auto& joint:mapper.joints()) {
        hinges+=joint.hinge;
        const auto a=bodies[joint.parent]*joint.parentFrame;
        const auto b=bodies[joint.child]*joint.childFrame;
        assert((a.getOrigin()-b.getOrigin()).length()<1e-5f);
        assert(std::abs(a.getRotation().dot(b.getRotation()))>.99999f);
    }
    assert(hinges==4);
    const auto distal=mapper.renderPose(fixture.skeleton.restLocal,bodies);
    assert(glm::distance(glm::vec3(distal[13][3]),glm::vec3(fixture.world[13][3]))<1e-5f);
    bodies[RightForearm].getOrigin() += btVector3(.05f,.02f,0);
    const auto transformed=mapper.renderPose(fixture.skeleton.restLocal,bodies);
    assert(near(transformed[RightForearm][3].x-distal[RightForearm][3].x,.05f));
    assert(near(transformed[13][3].x-distal[13][3].x,.05f));
    const auto& neck=mapper.joints()[1];
    auto turn=bodies[Head];
    turn.setRotation(btQuaternion({0,1,0},.2f)*turn.getRotation());
    const auto target=PhysicalAnimationController::target(neck,bodies[Chest],turn);
    assert(std::abs(target.getAngleShortestPath()-.2f)<.001f);
    const glm::mat4 translated=glm::translate(glm::mat4(1),{.9f,.2f,-.4f})*fixture.world[Chest];
    assert(near(mapper.body(Chest,translated).getOrigin().x()-bodies[Chest].getOrigin().x(),.9f));
}

void clockTest() {
    Clock clock;
    int ticks=0;
    const auto tick=[&] { ++ticks; };
    clock.advance(stepSeconds*2.5f,tick);
    assert(ticks==2 && near(clock.interpolation(),.5f));
    clock.paused=true;
    clock.advance(.05f,tick);
    assert(ticks==2);
    clock.singleStep(tick);
    assert(ticks==3 && clock.interpolation()==1);
    clock.paused=false;
    clock.speed=.25f;
    clock.advance(stepSeconds*6.f,tick);
    assert(ticks==4 && near(clock.interpolation(),.5f));
    clock.speed=1.f;
    clock.hitStop(stepSeconds*3.f);
    clock.advance(stepSeconds*2.f,tick);
    assert(ticks==4);
    clock.advance(stepSeconds*3.f,tick,.5f);
    assert(ticks==5 && near(clock.interpolation(),.5f));
}

void inheritedVelocity(const Fixture& fixture) {
    Matrices previous=fixture.world;
    for (auto& m:previous) m[3].x-=.8f*stepSeconds;
    previous[Head]*=glm::rotate(glm::mat4(1),-.002f,glm::vec3(0,1,0));
    PhysicalCharacter character(SkeletonPhysicsMapper(fixture.skeleton,fixture.world),fixture.world,previous);
    assert(near(character.linearVelocity(Pelvis).x(),.8f));
    assert(character.angularVelocity(Head).length()>.15f);
    const auto before=character.transforms();
    const auto velocity=character.linearVelocity(Pelvis);
    character.setSelfCollision(false);
    assert(character.transforms()[Pelvis]==before[Pelvis]);
    assert(character.linearVelocity(Pelvis)==velocity);
}

void collisionFilter(const Fixture& fixture) {
    SkeletonPhysicsMapper mapper(fixture.skeleton,fixture.world);
    auto overlap=fixture.world;
    overlap[LeftForearm]=mapper.bone(LeftForearm,mapper.body(RightForearm,overlap[RightForearm]));
    PhysicalCharacter character(std::move(mapper),overlap,overlap);
    const auto overlaps=[&] {
        for (const auto& contact:character.contacts())
            if ((contact.part==RightForearm && contact.other==LeftForearm) ||
                (contact.part==LeftForearm && contact.other==RightForearm)) return true;
        return false;
    };
    assert(overlaps());
    character.setSelfCollision(false);
    assert(!overlaps());
}

void behaviorAndAirborneSupport(const Fixture& fixture) {
    PhysicalBehaviorController behavior;
    BalanceState sample;
    sample.center={0,.98f,0};
    sample.supportConfidence=1;
    sample.captureMargin=.05f;
    assert(behavior.update(sample,false,false,0,0,0,Mode::Balancing)==Behavior::Stable);
    sample.velocity={.28f,0,0};
    assert(behavior.update(sample,false,false,.16f,0,0,Mode::Balancing)==Behavior::Disturbed);
    assert(behavior.update(sample,true,false,.21f,0,0,Mode::Balancing)==Behavior::Recovering);
    assert(behavior.update(sample,true,false,.45f,0,0,Mode::Balancing)==Behavior::Staggering);
    sample.supportConfidence=0;
    sample.center.setY(.62f);
    for (int step=0;step<40;++step) behavior.update(sample,false,false,.7f,1,0,Mode::Balancing);
    assert(behavior.state()==Behavior::Falling && behavior.drive()<.3f);
    sample.velocity={0,0,0};
    assert(behavior.update(sample,false,true,.8f,.1f,0,Mode::Balancing)==Behavior::GroundContact);
    for (int step=0;step<35;++step) behavior.update(sample,false,true,.8f,.1f,0,Mode::Balancing);
    assert(behavior.state()==Behavior::Settling);

    Matrices elevated=fixture.world;
    for (auto& bone:elevated) bone[3].y+=.5f;
    PhysicalCharacter character(SkeletonPhysicsMapper(fixture.skeleton,fixture.world),elevated,elevated);
    character.disturb(Chest,{2,0,0},{0,.1f,0});
    for (int step=0;step<10;++step) character.tick(elevated,Mode::Tracking,Style::Arcade);
    const auto poses=character.transforms();
    const auto reported=character.metrics(character.mapper().renderPose(fixture.skeleton.restLocal,poses),poses);
    assert(reported.assist==0 && reported.groundContacts==0);
    assert(reported.externalWork>0 && reported.kinetic>0 && character.linearVelocity(Pelvis).y()<0);
}

void simulation(const Fixture& fixture) {
    auto first=fixture.create(), second=fixture.create();
    float maxAnchor=0, maxLength=0, maxSelf=0, maxGround=0, sumError=0;
    unsigned grounds=0;
    for (unsigned i=0;i<900;++i) {
        if (i==360) {
            first->disturb(Chest,{2,0,1},{0,.08f,0});
            second->disturb(Chest,{2,0,1},{0,.08f,0});
        }
        auto goal=fixture.world;
        goal[Head]*=glm::rotate(glm::mat4(1),.18f*std::sin(i*.022f),glm::vec3(0,1,0));
        const auto before=first->transforms();
        const auto velocity=first->linearVelocity(Pelvis);
        const auto mode=i>=720 ? Mode::Free : Mode::Balancing;
        first->tick(goal,mode,Style::Arcade);
        second->tick(goal,mode,Style::Arcade);
        const auto shown=first->transforms();
        const auto reproduced=second->transforms();
        const auto rendered=first->mapper().renderPose(fixture.skeleton.restLocal,shown);
        const auto metrics=first->metrics(rendered,shown);
        for (int part=0;part<PartCount;++part) {
            assert((shown[part].getOrigin()-reproduced[part].getOrigin()).length()<1e-5f);
            assert(std::abs(shown[part].getRotation().dot(reproduced[part].getRotation()))>.9999f);
        }
        assert(std::isfinite(metrics.trackingRms) && metrics.renderMax<1e-6f);
        for (const auto& c:first->contacts()) {
            for (const auto& link:first->mapper().joints()) {
                if (c.other>=0) assert(!((c.part==link.child && c.other==link.parent) ||
                                         (c.other==link.child && c.part==link.parent)));
            }
        }
        if (i==720) {
            assert((shown[Pelvis].getOrigin()-before[Pelvis].getOrigin()).length()<.05f);
            assert((first->linearVelocity(Pelvis)-velocity).length()<1.f);
        }
        if (i>180 && i<720 && metrics.groundContacts>0) ++grounds;
        maxAnchor=std::max(maxAnchor,metrics.anchorMax);
        maxLength=std::max(maxLength,metrics.lengthMax);
        maxSelf=std::max(maxSelf,metrics.penetration);
        maxGround=std::max(maxGround,metrics.groundPenetration);
        sumError+=metrics.trackingRms;
        if (i==350 || i==690) assert(first->mode()!=Mode::Free && first->balance().center.y()>.75f);
    }
    std::cout<<"synthetic anchor_max="<<maxAnchor<<" length_max="<<maxLength
             <<" self_depth_max="<<maxSelf<<" ground_depth_max="<<maxGround
             <<" angle_rms_mean="<<sumError/900<<" ground_frames="<<grounds<<std::endl;
    assert(grounds>480);
    assert(maxAnchor<.035f && maxLength<.035f && maxSelf<.04f && maxGround<.04f);
    assert(sumError/900<.85f);
}

} // namespace

int main() {
    Fixture fixture;
    mapping(fixture);
    clockTest();
    inheritedVelocity(fixture);
    collisionFilter(fixture);
    behaviorAndAirborneSupport(fixture);
    simulation(fixture);
    std::cout<<"Physical animation tests passed\n";
}
