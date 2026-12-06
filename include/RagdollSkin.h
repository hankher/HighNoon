#pragma once
#include "Duel.h"

class RagdollSkin {
public:
    explicit RagdollSkin(const Ragdoll& ragdoll) {
        for (std::size_t i=0;i<bones.size();++i) {
            const auto link=ragdoll.links[i];
            const Point a=Ragdoll::rest[link.a], b=Ragdoll::rest[link.b];
            const Point bind=b-a, moved=ragdoll.p[link.b]-ragdoll.p[link.a];
            const float bindLength=Ragdoll::norm(bind), movedLength=Ragdoll::norm(moved);
            const Point from=bind*(1.f/bindLength);
            const Point to=movedLength>.0001f ? moved*(1.f/movedLength) : from;
            const Point v=Ragdoll::cross(from,to);
            const float cosine=std::clamp(Ragdoll::dot(from,to),-1.f,1.f);
            const Point perpendicular=std::abs(from.z)<.7f ? Point{0,0,1} : Point{1,0,0};
            const Point halfTurn=Ragdoll::cross(from,perpendicular);
            bones[i]={a,bind,ragdoll.p[link.a],v,halfTurn*(1.f/Ragdoll::norm(halfTurn)),
                      1.f/(bind.x*bind.x+bind.y*bind.y),cosine};
        }
    }

    Ragdoll::Point sample(Vec point) const {
        Point position{};
        float total=0;
        for(const auto& bone:bones) {
            const Vec relative{point.x-bone.origin.x,point.y-bone.origin.y};
            const Vec axis{bone.axis.x,bone.axis.y};
            const float at=std::clamp(dot(relative,axis)*bone.inverseXY,0.f,1.f);
            const Vec away=relative-axis*at;
            const float distance=dot(away,away);
            const float inv=1.f/(distance+310.f);
            const float weight=inv*inv;
            const float surface=9.f+15.f/(1.f+distance*.004f);
            const Point local{relative.x,relative.y,bone.axis.z*at+surface};
            position=position+(bone.destination+rotate(bone,local))*weight;
            total+=weight;
        }
        return position*(1.f/total);
    }

    Vec deform(Vec samplePoint) const {
        const auto position=sample(samplePoint);
        return {position.x,position.y};
    }

private:
    using Point=Ragdoll::Point;
    struct Bone {
        Point origin,axis,destination,turn,halfTurn;
        float inverseXY,cosine;
    };
    // The pelvis-to-head link is a solver brace, outside the skin weights.
    std::array<Bone,10> bones{};
    static Point rotate(const Bone& bone, Point p) {
        if (bone.cosine<-.999f)
            return bone.halfTurn*(2.f*Ragdoll::dot(bone.halfTurn,p))-p;
        const Point v=Ragdoll::cross(bone.turn,p);
        return p+v+Ragdoll::cross(bone.turn,v)*(1.f/(1.f+bone.cosine));
    }
};
