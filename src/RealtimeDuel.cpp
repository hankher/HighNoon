#include "RenderPrimitives.h"
#include "RenderDiagnostics.h"
#include "LiveModel.h"
#include "LivePhysics.h"
#include "RealtimeDuel.h"
#include "CombatEffects.h"
#include "CharacterDamageRenderer.h"
#include "Duel.h"
#include "Bonus.h"
#include "RuntimeAssets.h"
#include <glm/gtc/matrix_transform.hpp>
#include <array>
#include <cmath>
#include <stdexcept>
#include "physics/PhysicalAnimation.h"
#include <cstdlib>
#include <iomanip>
#include <sstream>

namespace {
constexpr float basePixels=130;
enum Motion { Idle, Ready, Draw, Aim, Recoil, Hit, Stagger, Victory };
constexpr std::array<int,8> starts{0,30,60,70,74,81,93,108};
constexpr std::array<int,8> sizes{30,30,10,4,7,12,15,18};

glm::vec3 unit(glm::vec3 value,glm::vec3 fallback) {
    const float length=glm::length(value);
    return length>.0001f ? value/length : fallback;
}
glm::quat turn(glm::vec3 from,glm::vec3 to) {
    from=unit(from,{1,0,0}); to=unit(to,{1,0,0});
    if (glm::dot(from,to)<-.9999f) {
        const auto axis=unit(glm::cross(from,{0,0,1}),{0,1,0});
        return glm::angleAxis(3.14159265f,axis);
    }
    return glm::normalize(glm::quat(1+glm::dot(from,to),glm::cross(from,to)));
}
glm::quat orientation(const glm::mat4& m) {
    return glm::quat_cast(glm::mat3(unit(m[0],{1,0,0}),unit(m[1],{0,1,0}),unit(m[2],{0,0,1})));
}
float smooth(float t) {
    t=std::clamp(t,0.f,1.f);
    return t*t*(3-2*t);
}
float clipTime(Motion motion,float age) {
    const float frame=age*30;
    const float local=motion==Idle || motion==Ready ? std::fmod(frame,float(sizes[motion]-1)) :
                      std::clamp(frame,0.f,float(sizes[motion]-1));
    return (starts[motion]+local)/30;
}

struct DynamicSettings {
    physical::Settings body;
    float impactScale=1, contactAlert=.012f;
    DynamicSettings() {
        body.jointStrength=1.20f;
        body.jointDamping=1.05f;
        body.transition=.13f;
        body.footCcd=true;
    }

    bool load(std::istream& source) {
        DynamicSettings next;
        const auto bounded=[](std::istringstream& line,float& value,float lo,float hi) {
            return bool(line>>value) && std::isfinite(value) && value>=lo && value<=hi;
        };
        for (std::string text;std::getline(source,text);) {
            std::istringstream line(text.substr(0,text.find('#')));
            std::string key,extra;
            if (!(line>>key)) continue;
            if (key=="mode" || key=="style") {
                if (!(line>>extra)) return false; // Ignore settings from older builds.
            } else {
                bool valid=false;
                if (key=="joint_strength") valid=bounded(line,next.body.jointStrength,.3f,2.f);
                else if (key=="joint_damping") valid=bounded(line,next.body.jointDamping,.35f,2.f);
                else if (key=="balance_strength") valid=bounded(line,next.body.balanceStrength,0,2.f);
                else if (key=="pelvis_assist") valid=bounded(line,next.body.pelvisAssist,0,1.25f);
                else if (key=="transition") valid=bounded(line,next.body.transition,.05f,.6f);
                else if (key=="friction") valid=bounded(line,next.body.friction,.2f,1.15f);
                else if (key=="impact_scale") valid=bounded(line,next.impactScale,.5f,1.4f);
                else if (key=="contact_alert_depth") valid=bounded(line,next.contactAlert,.002f,.050f);
                if (!valid) return false;
            }
            if (line>>extra) return false;
        }
        *this=next;
        return true;
    }
};

const char* behaviorName(physical::Behavior behavior) {
    constexpr const char* names[]{"stable","ready","disturbed","recovery","stagger","losing","falling","contact","settling"};
    return names[static_cast<unsigned>(behavior)];
}

class Actor {
public:
    LiveModel model;
    Actor(const std::string& path,bool own) : model(path),side(own ? 1.f : -1.f) {
        const auto bone=[&](const char* a,const char* b) {
            const int first=model.find(a);
            const int result=first>=0 ? first : model.find(b);
            if (result<0) throw std::runtime_error(std::string("Missing joint: ")+a+" in "+path);
            return result;
        };
        hip=bone("Hips","Pelvis"); chest=bone("Spine2","Chest"); head=bone("Head","Head");
        arms={{{bone("RightArm","UpperArm_R"),bone("RightForeArm","LowerArm_R"),bone("RightHand","Hand_R")},
               {bone("LeftArm","UpperArm_L"),bone("LeftForeArm","LowerArm_L"),bone("LeftHand","Hand_L")}}};
        legs={{{bone("RightUpLeg","UpperLeg_R"),bone("RightLeg","LowerLeg_R"),bone("RightFoot","Foot_R")},
               {bone("LeftUpLeg","UpperLeg_L"),bone("LeftLeg","LowerLeg_L"),bone("LeftFoot","Foot_L")}}};
        hatNode=model.find("RT_DetachableHat");
        for (const auto* limbs:{&arms,&legs})
            for (const auto& chain:*limbs)
                for (std::size_t i=1;i<chain.size();++i)
                    if (model.parent(chain[i])!=chain[i-1])
                        throw std::runtime_error("Unexpected IK chain in "+path);
        for (int i=0;i<2;++i) toe[i]=model.find(i==0 ? "RightToeBase" : "LeftToeBase");
        model.evaluate(model.sample(clipTime(Aim,.055f)),world);
        const int wrist=arms[0][2], middle=model.find("RightHandMiddle1");
        const auto wristBasis=orientation(world[wrist]);
        gripFrame=glm::inverse(wristBasis);
        const auto palm=middle>=0 ? (point(middle)-point(wrist))*.65f :
            unit(point(wrist)-point(arms[0][1]),{1,0,0})*.043f;
        gripCenter=gripFrame*palm;
    }
    void reset(LivePhysics& physics) {
        physics.clear(bodies,joints);
        motion=Idle; age=armedAge=recoil=releaseDelay=0;
        pose.clear(); previous.clear(); blended.clear(); impactSequence=0; ammo=6;
        palmContact.reset();
        aimedElevation=0;
        hat=nullptr; dropped=nullptr; hasGun=false; death=false;
        airborneParts.clear();
        woundSurfaces.clear();
        active.reset();
        physicalLocal.clear();
        physicalClock={};
        physicalPalm=false;
        pendingRecoil=false;
        physicalTicks=0;
        maxMotors=0;
        physicalSeconds=0;
        maxAnchor=maxContact=0;
    }
    Vec screen(glm::vec3 value) const {
        return {base.x+side*value.x*pixels,base.y-value.y*pixels};
    }
    glm::mat4 basis(Vec camera={}) const {
        return glm::translate(glm::mat4(1),{base.x+camera.x,base.y+camera.y,0})*
               glm::scale(glm::mat4(1),{side*pixels,-pixels,pixels});
    }
    glm::vec3 point(int node) const { return model.position(world,node); }
    glm::vec3 neckBase() const {
        const auto shoulders=(point(arms[0][0])+point(arms[1][0]))*.5f;
        return glm::mix(point(chest),shoulders,.80f);
    }

    void initializePhysical(Character& character,const DynamicSettings& settings,float viewProgress) {
        const auto neutral=model.sample(clipTime(Idle,0));
        model.evaluate(neutral,world);
        base=character.pos;
        pixels=basePixels*(1.f-.20f*viewProgress);
        holsterReference=orientation(world[hip]);
        const float right=point(arms[0][0]).z>=point(chest).z ? 1.f : -1.f;
        holsterOffset={.018f,-.045f,right*.195f};
        physical::Skeleton rig;
        const auto rest=model.restPose();
        for (std::size_t i=0;i<rest.size();++i) {
            rig.parents.push_back(model.parent(int(i)));
            rig.restLocal.push_back(rest[i].matrix());
        }
        rig.nodes={hip,chest,head,arms[0][0],arms[0][1],arms[1][0],arms[1][1],
                   legs[0][0],legs[0][1],legs[0][2],legs[1][0],legs[1][1],legs[1][2]};
        rig.toes=toe;
        physical::SkeletonPhysicsMapper map(std::move(rig),world);
        const auto& gunArm=arms[0];
        const auto upper=orientation(world[gunArm[0]]);
        const auto upperDirection=unit(point(gunArm[1])-point(gunArm[0]),{0,-1,0});
        const auto forearmDirection=unit(point(gunArm[2])-point(gunArm[1]),upperDirection);
        const auto bend=unit(glm::cross(upperDirection,forearmDirection),{0,0,1});
        gunArmDirection=glm::inverse(upper)*upperDirection;
        gunElbowAxis=glm::inverse(upper)*bend;
        gunElbowReference=glm::inverse(upper)*orientation(world[gunArm[1]]);
        gunElbowFlex=std::atan2(glm::length(glm::cross(upperDirection,forearmDirection)),
                                glm::dot(upperDirection,forearmDirection));
        float sole=10.f;
        for (const auto foot:{physical::RightFoot,physical::LeftFoot}) {
            const auto shape=map.shape(foot);
            btVector3 low,high;
            shape->getAabb(map.body(foot,world[map.skeleton().nodes[foot]]),low,high);
            sole=std::min(sole,low.y());
        }
        floorOffset=-sole+.002f;
        offsetGoal(world);
        active=std::make_unique<physical::PhysicalCharacter>(std::move(map),world,world,settings.body);
        for (const auto& transform:neutral) physicalLocal.push_back(transform.matrix());
        character.physicalPose=true;
    }

    // 保持原有剛體，切換姿勢追蹤與倒地時繼承當前線速度和角速度。
    bool updatePhysical(Character& character,LivePhysics& props,float dt,bool armed,bool waiting,bool won,
                        Vec target,glm::vec3 muzzle,DamageVisualState effects,bool refreshAim,
                        const DynamicSettings& settings,bool supportOnly=false) {
        character.awaitVisualGround=true;
        character.livePose=true;
        const bool fell=!character.alive() && !death;
        death|=fell;
        const auto& impact=character.liveImpact;
        const bool newHit=impactSequence!=impact.sequence;
        impactSequence=impact.sequence;
        if (ammo!=character.gun.ammo) {
            ammo=character.gun.ammo;
            recoil=.21f;
            pendingRecoil=true;
            if (death && hasGun && character.firedLast!=FinalTriggerPhase::Inactive) releaseDelay=.10f;
        }
        active->controls=settings.body;
        physicalTicks=0;
        maxMotors=0;
        maxAnchor=maxContact=0;
        physicalClock.advance(dt,[&] {
            using namespace physical;
            constexpr std::array<Part,CharacterHitPose::SegmentCount> parts{
                Head,Chest,Pelvis,RightArm,RightForearm,LeftArm,LeftForearm,
                RightThigh,RightShin,LeftThigh,LeftShin,Chest
            };
            for (const auto& strike:character.physicalImpacts) {
                const Part part=parts[strike.segment];
                const float sign=std::clamp(strike.direction.x*side,-1.f,1.f);
                const float gain=settings.impactScale;
                const bool decisive=strike.grade==ImpactGrade::Lethal || strike.grade==ImpactGrade::HeadshotKill;
                const float force=decisive ? 62.f : 22.5f*strike.intensity();
                const float lateral=(strike.segment==5 || strike.segment==6) ? -.31f : .23f;
                const btVector3 push=btVector3(sign*force,decisive ? 8.f : 1.f,lateral*force)*gain;
                const auto bodies=active->transforms();
                const auto pointOnBody=bodies[part].getOrigin()+btVector3(0,part==Head ? .064f : .105f,0);
                const float localShare=part==Head ? .27f : part==Chest || part==Pelvis ? 1.f : .59f;
                active->disturb(part,push*localShare,pointOnBody-bodies[part].getOrigin());
                if (localShare<1.f) {
                    const auto receiver=CharacterHitPose::isLeg(strike.segment) ? Pelvis : Chest;
                    active->disturb(receiver,push*(1-localShare),
                                    pointOnBody-bodies[receiver].getOrigin());
                }
            }
            character.physicalImpacts.clear();
            if (pendingRecoil) {
                active->disturb(RightForearm,{-character.liveBarrel.x*side*.95f,
                                             character.liveBarrel.y*.95f,.09f},{0,.04f,0});
                pendingRecoil=false;
            }
            recoil=std::max(0.f,recoil-stepSeconds);
            releaseDelay=std::max(0.f,releaseDelay-stepSeconds);
            if (armed && !death) armedAge+=stepSeconds;
            Mode requested=Mode::Balancing;
            if (death) {
                requested=Mode::Free;
                model.evaluate(pose.empty() ? model.sample(0) : pose,world);
            } else if (!supportOnly) {
                animateTarget(character,stepSeconds,armed,waiting,won,target,settings.body.transition);
                physicalLocal.clear();
                for (const auto& transform:pose) physicalLocal.push_back(transform.matrix());
            } else {
                model.evaluate(model.sample(0),world);
            }
            offsetGoal(world);
            const float aim=armed && !death && !won ? smooth((armedAge-.08f)/.16f) : 0.f;
            active->tick(world,requested,physical::Style::Arcade,
                         {!waiting && !armed,true,aim,std::min(1.16f,aimedElevation+.15f)});
            ++physicalTicks;
            physicalSeconds+=stepSeconds;
            const auto& touch=active->contacts();
            for (const auto& contact:touch) {
                if (contact.other>=0) continue;
                if (!physicalPalm && contact.part==LeftForearm && contact.impulse>.09f) {
                    physicalPalm=true;
                    palmContact=screen({contact.point.x(),0,contact.point.z()});
                }
                if (death && !character.visualGround && contact.impulse>.11f &&
                    (contact.part==Pelvis || contact.part==Chest || contact.part==Head))
                    character.visualGround=screen({contact.point.x(),0,contact.point.z()});
            }
            const auto sampled=active->transforms();
            const auto actual=active->mapper().renderPose(physicalLocal,sampled);
            const auto m=active->metrics(actual,sampled);
            maxAnchor=std::max(maxAnchor,m.anchorMax);
            maxContact=std::max(maxContact,m.groundPenetration);
            maxMotors=std::max(maxMotors,m.motorLimits);
        });
        world=active->mapper().renderPose(physicalLocal,active->transforms(physicalClock.interpolation()));
        character.pos.x=screen(point(hip)).x;
        const bool held=hasGun && (!death || character.finalTrigger.active() || releaseDelay>0);
        if (held) {
            aimPhysicalWrist(target,muzzle,death,refreshAim);
            updateWeapon(character,muzzle);
            if (!death && armedAge<.16f) character.liveMuzzle.reset();
        } else {
            if (hasGun && death) {
                placeWeapon();
                const auto velocity=active->linearVelocity(physical::RightForearm);
                const auto center=weapon*glm::translate(glm::mat4(1),{.11f,.018f,0});
                dropped=&props.prop(bodies,center,{.16f,.061f,.042f},.75f,
                                    glm::vec3(velocity.x(),velocity.y(),velocity.z())+glm::vec3(-.37f,.36f,.18f));
                airborneParts.push_back(dropped);
                hasGun=false;
            }
            character.liveMuzzle.reset();
        }
        if (!refreshAim && newHit && !hat && hatNode>=0 && effects!=DamageVisualState::Off &&
            (fell || (impact.grade==ImpactGrade::Heavy && impact.segment==0))) {
            const auto location=glm::translate(glm::mat4(1),model.hatCenter(world))*glm::mat4_cast(orientation(world[head]));
            const auto velocity=active->linearVelocity(physical::Head);
            hat=&props.prop(bodies,location,{.14f,.06f,.14f},.55f,
                            glm::vec3(velocity.x(),velocity.y(),velocity.z())*.53f+glm::vec3(-.65f,1.05f,.24f));
            hatInverse=glm::inverse(location);
            hatPose=world;
            airborneParts.push_back(hat);
        }
        character.liveGunHeld=hasGun;
        hitPose(character);
        return fell;
    }

    const char* physicalBehavior() const { return active ? behaviorName(active->behavior()) : "legacy"; }
    void telemetry(std::ostream& out,unsigned frame,const char* role,const Character& actor) const {
        if (!active) return;
        const auto bodies=active->transforms(physicalClock.interpolation());
        const auto m=active->metrics(active->mapper().renderPose(physicalLocal,bodies),bodies);
        const auto& com=active->balance();
        const auto& goal=active->targetPose();
        const auto [shoulder,elbow,wrist]=arms[0];
        out<<frame<<','<<role<<','<<physicalSeconds<<','<<physicalTicks<<','<<physicalBehavior()<<','
           <<actor.hp<<','<<actor.gun.ammo<<','<<com.center.x()<<','<<com.center.y()<<','<<com.center.z()<<','
           <<com.velocity.length()<<','<<com.grounded[0]<<','<<com.grounded[1]<<','<<m.groundContacts<<','
           <<maxAnchor<<','<<maxContact<<','<<m.lengthMax<<','<<m.renderMax<<','<<m.trackingRms<<','
           <<m.penetration<<','<<m.worstJoint<<','<<m.deepestPart<<','<<m.assist<<','<<m.externalWork<<','
           <<m.kinetic<<','<<m.motorWork<<','<<maxMotors<<','<<actor.liveMuzzle.has_value()<<','
           <<actor.visualGround.has_value()<<','<<aimedElevation<<','
           <<(screen(point(elbow)).y-screen(point(shoulder)).y)<<','
           <<(goal[shoulder][3].y-goal[elbow][3].y)*pixels<<','
           <<(screen(point(wrist)).y-screen(point(shoulder)).y)<<'\n';
    }
    bool contactAlert(float threshold) const { return maxContact>threshold; }

    void placeBonusTargets(Bonus& bonus) const {
        if (world.empty() || bonus.finished) return;
        const auto top=model.hatCenter(world)+glm::vec3(0,.045f,0);
        bonus.targets[0].pos=screen(top)-Vec{0,14};
        if (bonus.stage==2) {
            for (unsigned i=0;i<arms.size();++i)
                bonus.targets[i+1].pos=screen(point(arms[i][2]))-Vec{0,17};
            bonus.targets[3].pos=screen(point(legs[0][1]))-Vec{0,18};
            bonus.targets[4].pos=screen(point(legs[0][2]))-Vec{0,9};
        }
    }

    void draw(GLuint shader,const LiveModel& prop,const LiveModel::Matrices& propPose,
              const glm::mat4& projection,Vec shift,DamageVisualState effects,const Character& character
              ,const LiveModel& holster,const LiveModel::Matrices& holsterPose,bool showWeapon=true
              ) const {
        if (world.empty()) return;
        const auto actorBasis=basis(shift);
        constexpr auto hatRegion=LiveModel::show(LiveModel::Region::Hat);
        unsigned visible=LiveModel::all;
        if (hat) visible&=~hatRegion;
        const GLint woundCount=glGetUniformLocation(shader,"woundCount");
        std::array<glm::vec4,16> shapes,details,styles;
        const std::array<std::pair<int,int>,CharacterHitPose::SegmentCount> woundBones{{
            {head,head},{chest,hip},{hip,hip},{arms[0][0],arms[0][1]},{arms[0][1],arms[0][2]},
            {arms[1][0],arms[1][1]},{arms[1][1],arms[1][2]},
            {legs[0][0],legs[0][1]},{legs[0][1],legs[0][2]},
            {legs[1][0],legs[1][1]},{legs[1][1],legs[1][2]},{chest,head}
        }};
        unsigned shown=0;
        if (effects!=DamageVisualState::Off && character.hitPose) {
            const auto& marks=character.marks;
            const auto cached=woundSurfaces.size();
            woundSurfaces.resize(marks.size());
            for (std::size_t i=marks.size();i>0 && shown<shapes.size();) {
                const auto& mark=marks[--i];
                if (!mark.attachment) continue;
                const auto attachment=*mark.attachment;
                const auto& capsule=character.hitPose->segments[attachment.segment];
                auto& location=woundSurfaces[i];
                if (i>=cached) {
                    const auto p=character.hitPose->place(attachment);
                    if (p) {
                        const auto anchor=*p+character.pos+shift;
                        const auto [a,b]=woundBones[attachment.segment];
                        const float nearDepth=attachment.segment==CharacterHitPose::Neck ? neckBase().z : point(a).z;
                        const float depth=glm::mix(nearDepth,point(b).z,attachment.along)*pixels;
                        location=model.findSurface(world,actorBasis,visible,{anchor.x,anchor.y,depth},
                                                   std::clamp(capsule.radius*1.35f,18.f,32.f));
                    }
                }
                if (!location || (effects==DamageVisualState::Reduced && !mark.critical)) continue;
                const float seed=.68f+float((i*43+attachment.segment*17)%101)*.163f;
                const float spread=1.f+.33f*(1.f-std::exp(-mark.age/2.f));
                const float radius=std::clamp(capsule.radius*.45f,4.7f,8.2f)*spread*(mark.critical ? 1.13f : 1.f);
                shapes[shown]={location->position,radius*location->unitsPerPixel};
                details[shown]={location->normal,seed};
                styles[shown]={float(location->mesh),std::clamp(mark.age/16.f,0.f,1.f),
                               effects==DamageVisualState::Reduced ? .63f : 1.f,mark.critical ? 1.f : 0.f};
                ++shown;
            }
        }
        glUniform1i(woundCount,shown);
        if (shown) {
            glUniform4fv(glGetUniformLocation(shader,"woundShape[0]"),shown,&shapes.front()[0]);
            glUniform4fv(glGetUniformLocation(shader,"woundDetail[0]"),shown,&details.front()[0]);
            glUniform4fv(glGetUniformLocation(shader,"woundStyle[0]"),shown,&styles.front()[0]);
        }
        model.draw(shader,world,projection,actorBasis,visible);
        if (hat && effects!=DamageVisualState::Off)
            model.draw(shader,hatPose,projection,actorBasis*LivePhysics::pose(*hat)*hatInverse,hatRegion);
        glUniform1i(woundCount,0);
        if (!showWeapon) return;
        const auto socket=hipHolster();
        holster.draw(shader,holsterPose,projection,actorBasis*socket,LiveModel::all);
        if (dropped && effects!=DamageVisualState::Off)
            prop.draw(shader,propPose,projection,actorBasis*LivePhysics::pose(*dropped)*
                      glm::translate(glm::mat4(1),{-.11f,-.018f,0}),LiveModel::all);
        else if (hasGun) {
            if (!death && armedAge<.16f) {
                const auto stored=stowedWeapon(socket);
                const float drawn=smooth((armedAge-.095f)/.065f);
                const auto position=glm::mix(glm::vec3(stored[3]),glm::vec3(weapon[3]),drawn);
                const auto rotation=glm::slerp(orientation(stored),orientation(weapon),drawn);
                prop.draw(shader,propPose,projection,actorBasis*glm::translate(glm::mat4(1),position)*
                          glm::mat4_cast(rotation),LiveModel::all);
                return;
            }
            prop.draw(shader,propPose,projection,actorBasis*weapon,LiveModel::all);
        }
        else if (armedAge<=.095f)
            prop.draw(shader,propPose,projection,actorBasis*stowedWeapon(socket),LiveModel::all);
    }
    Vec ground() const { return screen({world.empty() ? 0.f : point(hip).x,0,0}); }
    bool down() const { return death; }
    std::optional<Vec> takePalmContact() {
        const auto contact=palmContact;
        palmContact.reset();
        return contact;
    }
    unsigned collectLandings(const LivePhysics& physics) {
        const auto count=airborneParts.size();
        airborneParts.erase(std::remove_if(airborneParts.begin(),airborneParts.end(),
                [&](const auto* part){return physics.grounded(*part);}),airborneParts.end());
        return unsigned(count-airborneParts.size());
    }

private:
    std::optional<Vec> palmContact;
    float side;
    float pixels=basePixels;
    Vec base;
    Motion motion=Idle;
    float age=0,armedAge=0,recoil=0,aimedElevation=0,releaseDelay=0;
    unsigned impactSequence=0;
    glm::quat gripFrame{1,0,0,0};
    glm::vec3 gripCenter{0};
    std::array<int,2> toe{};
    std::vector<const LivePhysics::Body*> airborneParts;
    int ammo=6;
    int hip=0,chest=0,head=0,hatNode=-1;
    std::array<std::array<int,3>,2> arms{},legs{};
    LiveModel::Pose pose,previous,blended;
    LiveModel::Matrices world,hatPose;
    mutable std::vector<std::optional<LiveModel::SurfacePoint>> woundSurfaces;
    LivePhysics::Bodies bodies;
    LivePhysics::Joints joints;
    LivePhysics::Body *hat=nullptr,*dropped=nullptr;
    glm::mat4 weapon{1},hatInverse{1};
    bool hasGun=false,death=false;

    std::unique_ptr<physical::PhysicalCharacter> active;
    physical::Clock physicalClock;
    physical::Matrices physicalLocal;
    glm::quat holsterReference{1,0,0,0};
    glm::vec3 holsterOffset{};
    glm::vec3 gunArmDirection{},gunElbowAxis{};
    glm::quat gunElbowReference{1,0,0,0};
    float gunElbowFlex=0;
    float floorOffset=0, physicalSeconds=0, maxAnchor=0, maxContact=0;
    unsigned physicalTicks=0;
    unsigned maxMotors=0;
    bool physicalPalm=false,pendingRecoil=false;

    void offsetGoal(physical::Matrices& goal) const {
        for (auto& matrix:goal) matrix[3].y+=floorOffset;
    }

    glm::mat4 hipHolster() const {
        const auto tilt=orientation(world[hip])*glm::inverse(holsterReference);
        return glm::translate(glm::mat4(1),point(hip)+tilt*holsterOffset)*glm::mat4_cast(tilt);
    }

    static glm::mat4 stowedWeapon(const glm::mat4& holster) {
        return glm::rotate(glm::translate(holster,{-.042f,.072f,.001f}),-1.5707963f,{0,0,1});
    }

    void aimGunArm(glm::vec3 direction,float extension,float weight) {
        const auto [shoulder,elbow,wrist]=arms[0];
        const float upper=glm::distance(point(shoulder),point(elbow));
        const float lower=glm::distance(point(elbow),point(wrist));
        if (std::min(upper,lower)<.003f) return;

        const float span=std::max((upper+lower)*extension,std::abs(upper-lower)+.001f);
        const float along=(upper*upper+span*span-lower*lower)/(2*span);
        const float outward=point(shoulder).z>=point(chest).z ? 1.f : -1.f;
        const glm::vec3 pole{0,-1,.28f*outward};
        const auto bend=unit(pole-direction*glm::dot(pole,direction),{0,0,outward});
        const auto upperGoal=unit(direction*along+bend*std::sqrt(std::max(0.f,upper*upper-along*along)),direction);
        const auto hingeGoal=unit(glm::cross(bend,direction),{0,0,1});

        // Match the arm's bend plane to the Bullet hinge before setting elbow flex.
        const auto current=orientation(world[shoulder]);
        auto aligned=turn(current*gunArmDirection,upperGoal)*current;
        aligned=turn(aligned*gunElbowAxis,hingeGoal)*aligned;
        rotate(shoulder,glm::slerp(current,aligned,weight)*glm::inverse(current));

        const float flex=std::acos(std::clamp((span*span-upper*upper-lower*lower)/(2*upper*lower),-1.f,1.f));
        const auto elbowGoal=orientation(world[shoulder])*
                             glm::angleAxis(flex-gunElbowFlex,gunElbowAxis)*gunElbowReference;
        const auto oldElbow=orientation(world[elbow]);
        rotate(elbow,glm::slerp(oldElbow,elbowGoal,weight)*glm::inverse(oldElbow));
    }

    void aimPhysicalWrist(Vec target,glm::vec3 muzzle,bool fallen,bool refresh) {
        const int wrist=arms[0][2];
        const auto root=point(wrist);
        const auto current=orientation(world[wrist]);
        const auto center=screen(root+current*gripCenter);
        const auto ray=target-center;
        const float forward=ray.x*side;
        float pitch=forward>0 || fallen ?
            std::clamp(std::atan2(-ray.y,std::max(18.f,forward)),-1.03f,1.03f) : -.09f;
        if (!fallen) {
            const auto sightRay=target-screen(root);
            const float sightForward=sightRay.x*side;
            if (sightForward>0) {
                const auto tip=glm::inverse(gripFrame)*gripCenter-glm::vec3(.001f,-.006f,0)+muzzle;
                const float offset=std::asin(std::clamp(tip.y*pixels/std::max(18.f,length(sightRay)),-.92f,.92f));
                pitch=std::clamp(std::atan2(-sightRay.y,std::max(18.f,sightForward))-offset,-1.03f,1.03f);
            }
        }
        if (fallen) pitch=std::clamp(pitch,glm::mix(.17f,-.32f,smooth((root.y-.10f)/.24f)),.55f);
        const auto goal=glm::angleAxis(pitch,glm::vec3(0,0,1))*glm::inverse(gripFrame);
        const auto correction=goal*glm::inverse(current);
        const bool firingAim=refresh && armedAge>=.30f;
        const float maxAngle=fallen ? .53f : firingAim ? 2.40f : 1.13f;
        const float angle=2.f*std::acos(std::clamp(std::abs(correction.w),0.f,1.f));
        const float raised=fallen || firingAim ? 1.f : smooth((armedAge-.15f)/.18f);
        const auto alignment=glm::slerp(glm::quat(1,0,0,0),correction,
                                       raised*std::min(1.f,maxAngle/std::max(angle,.001f)));
        const auto about=glm::translate(glm::mat4(1),root)*glm::mat4_cast(alignment)*
                         glm::translate(glm::mat4(1),-root);
        for (int i=wrist;i<int(world.size());++i) {
            int parent=i;
            while (parent>=0 && parent!=wrist) parent=model.parent(parent);
            if (parent==wrist) world[i]=about*world[i];
        }
    }

    void animateTarget(Character& character,float dt,bool armed,bool waiting,bool won,
                       Vec target,float transition) {
        const Motion desired=won ? Victory : !armed ? (waiting ? Idle : Ready) :
            armedAge<.30f ? Draw : recoil>0 ? Recoil : Aim;
        if (motion!=desired) {
            motion=desired; previous=blended; age=0;
        }
        age+=dt;
        pose=model.sample(clipTime(motion,age));
        const float t=std::clamp(age/transition,0.f,1.f);
        const float blend=t*t*(3-2*t);
        if (previous.size()==pose.size() && blend<1)
            for (std::size_t i=0;i<pose.size();++i) {
                pose[i].position=glm::mix(previous[i].position,pose[i].position,blend);
                pose[i].scale=glm::mix(previous[i].scale,pose[i].scale,blend);
                pose[i].rotation=glm::slerp(previous[i].rotation,pose[i].rotation,blend);
            }
        blended=pose;
        model.evaluate(pose,world);
        const auto hipsParent=glm::inverse(world[model.parent(hip)]);
        pose[hip].position+=glm::vec3(hipsParent*glm::vec4(character.bodySpeed*side*.00023f,0,0,0));
        model.evaluate(pose,world);
        const float shotAge=.21f-recoil;
        const float kick=recoil>0 ? (1-std::exp(-shotAge*105))*std::exp(-shotAge*18) : 0;
        rotate(chest,glm::angleAxis(-character.damageState.fatigue()*.047f+kick*.085f,glm::vec3(0,0,1)));
        hasGun=armed && armedAge>.095f;
        character.aiWeaponReady=armedAge>=.30f;
        if (hasGun) {
            const auto shoulderScreen=screen(point(arms[0][0]));
            const float forward=side*(target.x-shoulderScreen.x);
            const float elevation=forward<=0 ? -.09f :
                std::clamp(std::atan2(shoulderScreen.y-target.y,std::max(18.f,forward)),-1.03f,1.03f);
            aimedElevation=glm::mix(aimedElevation,elevation,1-std::exp(-92.f*dt));
            const float lift=kick*.32f;
            const float pitch=aimedElevation+lift;
            const float draw=std::clamp((armedAge-.095f)/.205f,0.f,1.f);
            const float reach=smooth(draw*1.20f);
            const int wrist=arms[0][2];
            // 肩肘先抬高，手腕再對準滑鼠指向的位置，避免瞄高時手肘垂下。
            const float armPitch=std::min(1.16f,pitch+.15f*reach);
            aimGunArm({std::cos(armPitch),std::sin(armPitch),0},1.f-kick*.045f,reach);
            const float drawAngle=pitch-(1-draw)*1.30f;
            const auto desiredWrist=glm::angleAxis(drawAngle,glm::vec3(0,0,1))*glm::inverse(gripFrame);
            const auto oldWrist=orientation(world[wrist]);
            rotate(wrist,glm::slerp(oldWrist,desiredWrist,smooth(draw*1.45f))*glm::inverse(oldWrist));
        }
    }

    void rotate(int node,glm::quat delta) {
        const int parent=model.parent(node);
        const glm::quat frame=parent<0 ? glm::quat(1,0,0,0) : orientation(world[parent]);
        pose[node].rotation=glm::normalize(glm::inverse(frame)*delta*frame*pose[node].rotation);
        model.evaluate(pose,world);
    }
    void placeWeapon() {
        const auto wrist=arms[0][2];
        const auto hand=orientation(world[wrist]);
        const auto rotation=hand*gripFrame;
        const auto center=point(wrist)+hand*gripCenter;
        weapon=glm::translate(glm::mat4(1),center-rotation*glm::vec3(.001f,-.006f,0))*
               glm::mat4_cast(rotation);
    }
    void updateWeapon(Character& character,glm::vec3 muzzle) {
        placeWeapon();
        const auto tip=glm::vec3(weapon*glm::vec4(muzzle,1));
        const auto barrel=glm::vec3(weapon[0]);
        const Vec flat{side*barrel.x,-barrel.y};
        const float projectedLength=length(flat);
        if (projectedLength>.07f && tip.y>.018f) {
            character.liveMuzzle=screen(tip);
            character.liveBarrel=flat*(1/projectedLength);
        } else {
            // A muzzle under the floor may clear on the next physics tick.
            character.liveMuzzle.reset();
        }
    }
    void hitPose(Character& actor) const {
        CharacterHitPose result;
        const auto set=[&](int segment,int a,int b,float radius,bool critical=false) {
            result.segments[segment]={screen(point(a))-actor.pos,screen(point(b))-actor.pos,radius*pixels,critical};
        };
        const auto crown=screen(point(head)+glm::vec3(world[head][1])*.08f);
        result.segments[0]={screen(point(head))-actor.pos+Vec{0,-4},crown-actor.pos+Vec{0,-14},.089f*pixels,true};
        set(1,chest,hip,.162f);
        set(2,hip,hip,.137f);
        result.segments[CharacterHitPose::Neck]={screen(neckBase())-actor.pos,screen(point(head))-actor.pos,.078f*pixels};
        for (int i=0;i<2;++i) {
            set(3+i*2,arms[i][0],arms[i][1],.061f);
            set(4+i*2,arms[i][1],arms[i][2],.050f);
            set(7+i*2,legs[i][0],legs[i][1],.083f);
            set(8+i*2,legs[i][1],legs[i][2],.072f);
        }
        actor.hitPose=result;
    }
};

class GlPass {
public:
    GlPass() {
        glGetIntegerv(GL_CURRENT_PROGRAM,&program);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&buffer);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&drawFbo);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&readFbo);
        glGetIntegerv(GL_VIEWPORT,viewport);
        glGetIntegerv(GL_SCISSOR_BOX,scissorBox);
        glGetBooleanv(GL_COLOR_WRITEMASK,colorMask);
        glGetIntegerv(GL_DEPTH_FUNC,&depthFunc);
        glGetBooleanv(GL_DEPTH_WRITEMASK,&writeDepth);
        glGetIntegerv(GL_BLEND_SRC_RGB,&srcRgb);
        glGetIntegerv(GL_BLEND_DST_RGB,&dstRgb);
        glGetIntegerv(GL_BLEND_SRC_ALPHA,&srcAlpha);
        glGetIntegerv(GL_BLEND_DST_ALPHA,&dstAlpha);
        glGetIntegerv(GL_BLEND_EQUATION_RGB,&rgbEquation);
        glGetIntegerv(GL_BLEND_EQUATION_ALPHA,&alphaEquation);
        glGetIntegerv(GL_ACTIVE_TEXTURE,&activeTexture);
        for (unsigned i=0;i<textures.size();++i) {
            glActiveTexture(GL_TEXTURE0+i);
            glGetIntegerv(GL_TEXTURE_BINDING_2D,&textures[i]);
        }

        // 3D 投影維持 1280×720。同一個內容矩形也限制清除深度與背景以外的繪圖。
        int x=0,y=0,w=0,h=0;
        al_get_clipping_rectangle(&x,&y,&w,&h);
        const int bottom=viewport[1]+viewport[3]-y-h;
        glViewport(viewport[0]+x,bottom,w,h);
        glScissor(viewport[0]+x,bottom,w,h);
        glEnable(GL_SCISSOR_TEST);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_TRUE);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        glActiveTexture(GL_TEXTURE0);
        const GLfloat farDepth=1;
        glClearBufferfv(GL_DEPTH,0,&farDepth);
    }

    ~GlPass() {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,drawFbo);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,readFbo);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        glScissor(scissorBox[0],scissorBox[1],scissorBox[2],scissorBox[3]);
        glColorMask(colorMask[0],colorMask[1],colorMask[2],colorMask[3]);
        glDepthFunc(depthFunc);
        glDepthMask(writeDepth);
        glBlendFuncSeparate(srcRgb,dstRgb,srcAlpha,dstAlpha);
        glBlendEquationSeparate(rgbEquation,alphaEquation);
        restore(GL_DEPTH_TEST,depth);
        restore(GL_BLEND,blend);
        restore(GL_CULL_FACE,cull);
        restore(GL_SCISSOR_TEST,scissor);
        glUseProgram(program);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,buffer);
        for (unsigned i=0;i<textures.size();++i) {
            glActiveTexture(GL_TEXTURE0+i);
            glBindTexture(GL_TEXTURE_2D,textures[i]);
        }
        glActiveTexture(activeTexture);
    }

private:
    static void restore(GLenum name,GLboolean enable) { if (enable) glEnable(name); else glDisable(name); }
    GLint program=0,vao=0,buffer=0,drawFbo=0,readFbo=0,viewport[4]{},scissorBox[4]{};
    GLint activeTexture=0,depthFunc=0,srcRgb=0,dstRgb=0,srcAlpha=0,dstAlpha=0,rgbEquation=0,alphaEquation=0;
    std::array<GLint,3> textures{};
    GLboolean depth=glIsEnabled(GL_DEPTH_TEST),blend=glIsEnabled(GL_BLEND),
              cull=glIsEnabled(GL_CULL_FACE),scissor=glIsEnabled(GL_SCISSOR_TEST);
    GLboolean writeDepth=0,colorMask[4]{};
};

}

struct RealtimeDuel::Impl {
    RuntimeAssets& assets;
    LivePhysics physics;
    std::unique_ptr<Actor> player,enemy;
    LiveModel weapon;
    LiveModel::Matrices weaponPose;
    glm::vec3 muzzle;
    GLuint program=0;
    std::array<unsigned,2> impactLogged{};
    std::array<bool,2> triggerLogged{};
    DamageVisualState damage=DamageVisualState::Normal;
    DynamicSettings settings;
    std::unique_ptr<Actor> assistant;
    int assistantStage=0;
    LiveModel holster;
    LiveModel::Matrices holsterPose;
    int enemyId=1;
    unsigned telemetryFrame=0;
    std::ofstream telemetry;
    std::array<std::string,2> priorBehavior;
    bool contactAlerted=false;

    void reload() {
        std::ifstream source(assets.resolve("assets/dynamic-physics.cfg"));
        if (source && settings.load(source)) assets.log()<<"Dynamic physics settings: loaded\n";
        else assets.log()<<"Dynamic physics settings: defaults/current retained\n";
    }

    void loadCast(int round) {
        if (round!=enemyId) {
            const auto file="cast/enemy"+std::to_string(round)+".glb";
            auto candidate=std::make_unique<Actor>(path(assets,file.c_str()),false);
            enemy->reset(physics);
            enemy=std::move(candidate);
            enemyId=round;
        }
    }
    static std::string path(RuntimeAssets& assets,const char* name) {
        return assets.resolve(std::filesystem::path("assets/models/realtime")/name).u8string();
    }
    static std::string playerPath(RuntimeAssets& assets) {
        assets.log()<<"Realtime player: baked MPFB model with sleeve correction\n";
        return path(assets,"cast/player.glb");
    }
    explicit Impl(RuntimeAssets& a) : assets(a),player(std::make_unique<Actor>(playerPath(a),true)),
        enemy(std::make_unique<Actor>(path(a,"cast/enemy1.glb"),false)),
        weapon(path(a,"revolver.glb"))
        ,holster(path(a,"cast/holster.glb"))
        {
        weapon.evaluate(weapon.sample(0),weaponPose);
        holster.evaluate(holster.sample(0),holsterPose);
        const int marker=weapon.find("RT_Muzzle");
        if (marker<0) throw std::runtime_error("Weapon socket RT_Muzzle missing");
        muzzle=weapon.position(weaponPose,marker);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER,0);
        glBindTexture(GL_TEXTURE_2D,0);
        program=buildLiveShader();
        reload();
        if (std::getenv("HIGHNOON_PHYSICS_TELEMETRY")) {
            telemetry.open(a.dataPath("physical_telemetry.csv"),std::ios::trunc);
            if (telemetry) telemetry<<std::setprecision(8)
                <<"frame,actor,simulation_s,ticks,behavior,hp,ammo,com_x,com_y,com_z,com_speed,right_foot,left_foot,"
                  "ground_contacts,substep_anchor_max,substep_ground_max,length_error,render_error,tracking_rms,"
                  "self_depth,joint,deepest_part,assist_n,external_work_j,kinetic_j,motor_work_j,motor_limits_max,"
                  "muzzle_valid,torso_contact,aim_elevation,elbow_offset_px,elbow_goal_offset_px,wrist_offset_px\n";
        }
        a.log()<<"Realtime GLB: player_triangles="<<player->model.triangles()
               <<" enemy_triangles="<<enemy->model.triangles()<<" textures_rgba_mip_bytes="
               <<player->model.textureBytes()+enemy->model.textureBytes()<<" OpenGL="<<glGetString(GL_VERSION)<<'\n';
    }
    ~Impl() {
        player->reset(physics); enemy->reset(physics);
        if (assistant) assistant->reset(physics);
        glDeleteProgram(program);
    }

    using DrawActors=std::array<std::pair<const Actor*,const Character*>,2>;
    void drawActors(const DrawActors& actors,Vec shift,DamageVisualState effects,const Actor* unarmed=nullptr) {
        for (const auto& [actor,character]:actors) {
            if (!actor) continue;
            const auto point=actor->ground()+shift;
            renderPrimitives::filled_ellipse(point.x+12,point.y,actor->down() ? 69 : 45,8,
                                  al_map_rgba_f(.095f,.068f,.047f,.49f));
        }
        checkRenderErrors("background and character shadows");
        GlPass pass;
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program,"albedo"),0);
        glUniform1i(glGetUniformLocation(program,"normalMap"),1);
        glUniform1i(glGetUniformLocation(program,"surfaceMap"),2);
        const auto projection=glm::ortho(0.f,1280.f,720.f,0.f,-1000.f,1000.f);
        for (const auto& [actor,character]:actors) {
            if (!actor) continue;
            actor->draw(program,weapon,weaponPose,projection,shift,effects,*character
                        ,holster,holsterPose,actor!=unarmed
                        );
        }
        (void)unarmed;
    }
};

RealtimeDuel::RealtimeDuel(RuntimeAssets& assets) {
    const double started=al_get_time();
    glewExperimental=GL_TRUE;
    const auto glewStatus=glewInit();
    if (glewStatus!=GLEW_OK || !GLEW_VERSION_3_3) {
        const auto* version=glGetString(GL_VERSION);
        assets.log()<<"Realtime initialization failed: OpenGL 3.3 is required"
                    <<"; OpenGL="<<(version ? reinterpret_cast<const char*>(version) : "unavailable")
                    <<"; GLEW="<<glewGetErrorString(glewStatus)<<'\n';
        return;
    }
    while (glGetError()!=GL_NO_ERROR) {}
    try {
        impl=std::make_unique<Impl>(assets);
        assets.log()<<"Realtime GLB setup_ms="<<(al_get_time()-started)*1000<<'\n';
    } catch (const std::exception& e) {
        assets.log()<<"Realtime initialization failed: "<<e.what()<<'\n';
    }
}
RealtimeDuel::~RealtimeDuel()=default;
bool RealtimeDuel::available() const { return bool(impl); }
bool RealtimeDuel::reset(Duel& d) {
    d.feedback.useDirectionalJolt();
    impl->impactLogged={};
    impl->triggerLogged={};
    impl->player->reset(impl->physics);
    impl->enemy->reset(impl->physics);
    auto& state=*impl;
    if (state.assistant) state.assistant->reset(state.physics);
    state.priorBehavior={};
    state.contactAlerted=false;
    try {
        state.loadCast(d.round);
        state.player->initializePhysical(d.player,state.settings,d.viewProgress());
        state.enemy->initializePhysical(d.enemy,state.settings,d.viewProgress());
    } catch (const std::exception& e) {
        state.assets.log()<<"Advanced physics initialization failed: "<<e.what()<<'\n';
        state.player->reset(state.physics);
        state.enemy->reset(state.physics);
        d.player.physicalPose=d.enemy.physicalPose=false;
        return false;
    }
    state.assets.log()<<"Duel physics: advanced round="<<d.round<<" player="<<d.player.appearance<<'\n';
    update(d,0);
    return true;
}
void RealtimeDuel::update(Duel& d,float dt,bool refreshAim) {
    auto& s=*impl;
    s.physics.step(dt);
    const bool waiting=d.state==State::Waiting;
    const bool armed=!waiting && d.state!=State::Countdown;
    const Vec enemyTarget=!d.enemy.alive() ? d.player.pos+Vec{0,-137} :
        d.elapsed>0 ? d.enemy.aim : d.player.pos+Vec{0,-150};
    const auto logCombat=[&](std::size_t slot,const Character& actor,const char* name) {
        if (s.impactLogged[slot]!=actor.liveImpact.sequence) {
            s.impactLogged[slot]=actor.liveImpact.sequence;
            s.assets.log()<<"Realtime impact: "<<name<<" grade="<<impactName(actor.liveImpact.grade)
                          <<" segment="<<actor.liveImpact.segment<<" hp="<<actor.hp<<'\n';
        }
        if (!s.triggerLogged[slot] && actor.firedLast!=FinalTriggerPhase::Inactive) {
            s.triggerLogged[slot]=true;
            s.assets.log()<<"Final trigger: "<<name<<" phase="<<triggerName(actor.firedLast)
                          <<" ammo="<<actor.gun.ammo<<" direction="<<actor.liveBarrel.x<<','<<actor.liveBarrel.y<<'\n';
        }
    };
    logCombat(0,d.player,"player");
    logCombat(1,d.enemy,"opponent");
    bool playerFell=false,enemyFell=false;
    {
        playerFell=s.player->updatePhysical(d.player,s.physics,dt,armed,waiting,d.state==State::Win,d.aimPoint(),
                                          s.muzzle,s.damage,refreshAim,s.settings);
        if (!refreshAim)
            enemyFell=s.enemy->updatePhysical(d.enemy,s.physics,dt,armed,waiting,d.state==State::Lose,enemyTarget,
                                            s.muzzle,s.damage,false,s.settings);
        const auto observe=[&](Actor& actor,std::size_t id,const char* name,const Character& character) {
            const char* behavior=actor.physicalBehavior();
            if (s.priorBehavior[id]!=behavior) {
                s.priorBehavior[id]=behavior;
                s.assets.log()<<"Physical behavior: "<<name<<" "<<behavior<<'\n';
            }
            if (dt>0 && s.telemetry) actor.telemetry(s.telemetry,s.telemetryFrame,name,character);
        };
        if (!refreshAim) {
            observe(*s.player,0,"player",d.player);
            observe(*s.enemy,1,"opponent",d.enemy);
            if (dt>0) ++s.telemetryFrame;
            if (!s.contactAlerted && (s.player->contactAlert(s.settings.contactAlert) ||
                                     s.enemy->contactAlert(s.settings.contactAlert))) {
                s.assets.log()<<"Physical contact exceeded diagnostic depth threshold\n";
                s.contactAlerted=true;
            }
        }
        if (playerFell || enemyFell) s.assets.log()<<"Advanced KO reused initialized rigid bodies\n";
    }
    if (playerFell)
        s.assets.log()<<"Realtime ragdoll activated: player, Bullet joints=12\n";
    if (enemyFell)
        s.assets.log()<<"Realtime ragdoll activated: opponent, Bullet joints=12\n";
    const auto supportEvents=[&](Actor& actor,const char* name) {
        if (const auto palm=actor.takePalmContact()) {
            d.effects.dust(*palm,palm->x<640 ? -1.f : 1.f,6);
            s.assets.log()<<"Motion palm contact: "<<name<<" x="<<palm->x<<'\n';
        }
    };
    supportEvents(*s.player,"player");
    supportEvents(*s.enemy,"opponent");
}
void RealtimeDuel::reloadPhysicsSettings() { if (impl) impl->reload(); }
unsigned RealtimeDuel::takePartLandings() {
    auto& s=*impl;
    unsigned count=s.player->collectLandings(s.physics)+s.enemy->collectLandings(s.physics);
    if (s.assistant) count+=s.assistant->collectLandings(s.physics);
    return count;
}
void RealtimeDuel::draw(const Duel& d,DamageVisualState effects) {
    auto& s=*impl;
    s.damage=effects;
    s.drawActors({{{s.player.get(),&d.player},{s.enemy.get(),&d.enemy}}},d.cameraOffset(),effects);
}

bool RealtimeDuel::reset(Bonus& bonus) {
    auto& s=*impl;
    s.player->reset(s.physics);
    s.enemy->reset(s.physics);
    if (s.assistant) s.assistant->reset(s.physics);
    const bool usesAssistant=bonus.stage==2 || bonus.stage==3;
    try {
        if (usesAssistant) {
            if (s.assistantStage!=bonus.stage) {
                s.assistant=std::make_unique<Actor>(Impl::path(s.assets,
                    bonus.stage==2 ? "cast/assistant-balance.glb" : "cast/assistant-apple.glb"),true);
                s.assistantStage=bonus.stage;
            }
            s.assistant->initializePhysical(bonus.assistant,s.settings,0.f);
            s.assistant->placeBonusTargets(bonus);
        }
        s.player->initializePhysical(bonus.player,s.settings,0.f);
    } catch (const std::exception& error) {
        s.assets.log()<<"Advanced bonus setup failed: "<<error.what()<<'\n';
        s.player->reset(s.physics);
        if (s.assistant) s.assistant->reset(s.physics);
        bonus.reset(bonus.stage);
        return false;
    }
    s.assets.log()<<"Bonus physics: advanced stage="<<bonus.stage<<" assistant="<<usesAssistant<<'\n';
    return true;
}

void RealtimeDuel::update(Bonus& bonus,float dt,Vec target,bool refreshAim) {
    auto& s=*impl;
    s.physics.step(dt);
    s.player->updatePhysical(bonus.player,s.physics,dt,bonus.started,!bonus.inside,false,target,
                            s.muzzle,s.damage,refreshAim,s.settings);
    if (dt>0 && s.telemetry) s.player->telemetry(s.telemetry,s.telemetryFrame++,"bonus-player",bonus.player);
    if (!refreshAim && bonus.assistant.physicalPose) {
        const bool grounded=bonus.assistant.visualGround.has_value();
        if (s.assistant->updatePhysical(bonus.assistant,s.physics,dt,false,false,false,target,
                                       s.muzzle,s.damage,false,s.settings,true))
            s.assets.log()<<"Bonus assistant: physical impact\n";
        if (!grounded && bonus.assistant.visualGround) bonus.events.push_back(Event::GroundImpact);
        s.assistant->placeBonusTargets(bonus);
    }
}

void RealtimeDuel::draw(const Bonus& bonus,DamageVisualState effects) {
    auto& s=*impl;
    s.damage=effects;
    const auto* assistant=bonus.assistant.physicalPose ? s.assistant.get() : nullptr;
    s.drawActors({{{s.player.get(),&bonus.player},{assistant,&bonus.assistant}}},{},effects,assistant);
}
