#pragma once
#include "Duel.h"
#include "PoseMesh.h"

struct ArtTransform {
    Vec center;
    float angle;
    bool mirror;

    Vec vector(Vec point) const {
        if (mirror) point.x = -point.x;
        const float c = std::cos(angle), s = std::sin(angle);
        return {point.x*c - point.y*s, point.x*s + point.y*c};
    }

    Vec world(Vec point) const { return center + vector(point); }

    Vec local(Vec point) const {
        point = point - center;
        const float c = std::cos(angle), s = std::sin(angle);
        return {(point.x*c + point.y*s) * (mirror ? -1.f : 1.f),
                -point.x*s + point.y*c};
    }
};

inline bool artMirrored(const Character& c, bool own) {
    return !own && (c.bakedAim || c.appearance == 1 || c.appearance == 5 || c.appearance == 7 || c.appearance == 8);
}

inline ArtTransform characterArt(const Character& c, bool own) {
    const float angle = c.tilt * .8f;
    constexpr float hips = 103.2f;
    constexpr float offset = 120.f - hips;
    return {{c.pos.x + std::sin(angle)*offset,
             c.pos.y - hips - std::cos(angle)*offset + c.impactLift}, angle, artMirrored(c, own)};
}

inline Vec plantedCloth(const Character& c, ArtTransform transform, Vec art) {
    const Vec body = transform.world(art);
    const float legWeight = smooth01((art.y+3.f)/106.f);
    const float side = smooth01(((transform.mirror ? -art.x : art.x)+8.f)/16.f);
    const auto foot = [&](float delay) {
        const float progress=std::clamp((c.stepAge-delay)/.23f,0.f,1.f);
        const float horizontal=(c.stepStart-c.pos.x)*(1.f-smooth01(progress));
        const float lift=-7.f*std::sin(progress*3.14159265f);
        return Vec{horizontal,lift};
    };
    const Vec left = foot(c.bodySpeed > 0 ? .15f : .035f);
    const Vec right = foot(c.bodySpeed > 0 ? .035f : .15f);
    const Vec feet = left*(1.f-side)+right*side;
    const Vec neutral{c.pos.x + (transform.mirror ? -art.x : art.x), c.pos.y - 120.f + art.y};
    return body + (neutral + feet - body)*legWeight;
}

struct ArmPose {
    Vec shoulder, restElbow, elbow, hand, tip;
    float angle0, angle1, propAngle, rest0, rest1;
};

inline constexpr float barrelAboveGrip = 5.39f;

inline ArmPose presentationPose(const Character& c, bool own, Vec aim, float progress, float recoil = 0) {
    static constexpr float joints[10][6]={{66,50,46,84,65,107},{69,47,48,86,66,116},{68,48,49,78,62,107},{68,47,50,79,66,107},{68,49,58,82,72,107},{66,48,48,85,62,116},{73,49,50,86,62,111},{65,51,45,80,56,101},{76,49,57,86,73,112},{65,49,45,80,60,110}};
    constexpr float pi = 3.14159265f;
    const int art = own ? 0 : std::clamp(c.appearance, 1, 9);
    const auto point = [&](int i) {
        return Vec{(joints[art][i]/200.f-.5f)*180, (joints[art][i+1]/267.f-.5f)*240};
    };
    const auto rig=c.aimRig.value_or(AimRig{point(0),point(2),point(4)});
    const Vec shoulder=rig.shoulder, restElbow=rig.elbow, restHand=rig.grip;
    const Vec upper = restElbow - shoulder, lower = restHand - restElbow;
    const float upperLength = length(upper), lowerLength = length(lower);
    const float rest0 = std::atan2(upper.y, upper.x), rest1 = std::atan2(lower.y, lower.x);
    const auto transform = characterArt(c, own);
    const Vec target = transform.local(aim);
    const float facing = (own ? 1.f : -1.f) * (transform.mirror ? -1.f : 1.f);
    const float forward = facing > 0 ? 0 : pi;
    const float blend = smooth01(progress);
    const auto direction = [](float angle) { return Vec{std::cos(angle), std::sin(angle)}; };
    const auto mix = [blend](float a, float b) { return a + std::remainder(b-a, 2*pi)*blend; };
    const auto aimAngle = [&](Vec from) {
        const Vec offset = target - from;
        return forward + std::clamp(std::atan2(offset.y*facing, std::max(20.f, offset.x*facing)),
                                    -1.f, 1.f);
    };

    float aimDirection = aimAngle(shoulder);
    Vec elbow, hand;
    float upperAngle, lowerAngle;
    for (int i = 0; i < 5; ++i) {
        upperAngle = mix(rest0, aimDirection + .15f*facing);
        lowerAngle = mix(rest1, aimDirection - .10f*facing);
        elbow = shoulder + direction(upperAngle)*upperLength;
        hand = elbow + direction(lowerAngle)*lowerLength;
        const Vec axis=direction(aimDirection);
        aimDirection = aimAngle(hand + Vec{axis.y,-axis.x}*(barrelAboveGrip*facing));
    }
    const float propAngle = mix(rest1, aimDirection) - recoil*.17f*facing;
    const Vec axis=direction(propAngle);
    const Vec tip=hand + axis*31.f + Vec{axis.y,-axis.x}*(barrelAboveGrip*facing);
    return {shoulder, restElbow, elbow, hand, tip,
            upperAngle, lowerAngle, propAngle, rest0, rest1};
}

inline Vec visualTip(const Character& c, bool own, Vec aim, float progress) {
    if (c.bakedAim && progress>=.99f) {
        const bool mirror=artMirrored(c,own);
        const Vec origin=c.bakedAim->origin(c.pos,c.bakedAim->sample(c.pos,aim,mirror),mirror);
        return c.reactionLayer.active() ? origin+c.reactionLayer.offset(origin-c.pos,false) : origin;
    }
    return characterArt(c, own).world(presentationPose(c, own, aim, progress).tip);
}

inline Projectile launchProjectile(Character& c, bool own, Vec target, bool steadyAim=false) {
    const Vec previousAim=c.aim;
    c.aim = target;
    if (c.liveMuzzle) {
        const Vec origin=*c.liveMuzzle;
        const Vec ray=target-origin;
        const float side=own ? 1.f : -1.f;
        const float pitch=std::clamp(std::atan2(ray.y,std::max(18.f,side*ray.x)),-1.03f,1.03f);
        Vec direction=c.alive() ? Vec{side*std::cos(pitch),std::sin(pitch)} : c.liveBarrel;
        if (c.physicalPose && c.alive() && !steadyAim) {
            const Vec previous=previousAim-origin;
            const float basePitch=std::atan2(previous.y,std::max(18.f,side*previous.x));
            const float spread=own ? 0.f : std::clamp(pitch-basePitch,-.19f,.19f);
            const float barrel=std::atan2(c.liveBarrel.y,side*c.liveBarrel.x)+spread;
            direction={side*std::cos(barrel),std::sin(barrel)};
        }
        c.recoil=1;
        c.muzzleEffects.push_back({origin,direction});
        return {origin,origin,direction*2700.f,own};
    }
    if (c.bakedAim) {
        const auto& grid=*c.bakedAim;
        const bool mirror=artMirrored(c,own);
        const float index=grid.sample(c.pos,target,mirror);
        const Vec rest=grid.origin(c.pos,index,mirror);
        const Vec origin=c.reactionLayer.active() ? rest+c.reactionLayer.offset(rest-c.pos,false) : rest;
        const Vec ray=target-origin;
        const float side=mirror ? -1.f : 1.f;
        const float pitch=(grid.minimum+index*grid.spacing)*.01745329252f;
        const Vec direction=side*ray.x>=20.f ? ray*(1/length(ray))
                                           : Vec{side*std::cos(pitch),-std::sin(pitch)};
        c.recoil=1;
        c.muzzleEffects.push_back({origin,direction});
        return {origin,origin,direction*2700.f,own};
    }
    const auto pose = presentationPose(c, own, target, 1.f);
    const auto transform = characterArt(c, own);
    const Vec origin = transform.world(pose.tip);
    const Vec direction=transform.vector({std::cos(pose.propAngle),std::sin(pose.propAngle)});
    c.recoil = 1;
    c.muzzleEffects.push_back({origin, direction});
    return {origin, origin, direction*2700.f, own};
}
