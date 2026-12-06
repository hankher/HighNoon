#pragma once

#include "GameVector.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <optional>

struct HitCapsule {
    Vec a,b;
    float radius;
    bool critical=false;
};

struct CharacterHitPose {
    static constexpr std::size_t Neck=11;
    static constexpr std::size_t SegmentCount=Neck+1;
    static constexpr bool isLeg(std::size_t segment) { return segment>=7 && segment<Neck; }
    std::array<HitCapsule,SegmentCount> segments{};
    struct Contact { Vec point; bool critical; std::size_t segment; };
    struct Attachment { std::size_t segment; float along, across; };

    Attachment attach(std::size_t index,Vec point) const {
        const auto& capsule=segments[index];
        const Vec axis=capsule.b-capsule.a;
        const float size=length(axis);
        const Vec side=size>.001f ? Vec{-axis.y/size,axis.x/size} : Vec{1,0};
        const float along=std::clamp(dot(point-capsule.a,axis)/std::max(.001f,dot(axis,axis)),0.f,1.f);
        const float across=std::clamp(dot(point-capsule.a-axis*along,side),
                                      -.65f*capsule.radius,.65f*capsule.radius);
        return {index,along,across};
    }
    std::optional<Vec> place(Attachment mark) const {
        const auto& capsule=segments[mark.segment];
        if (capsule.radius<=0) return {};
        const Vec axis=capsule.b-capsule.a;
        const float size=length(axis);
        const Vec side=size>.001f ? Vec{-axis.y/size,axis.x/size} : Vec{1,0};
        return capsule.a+axis*mark.along+side*mark.across;
    }

    std::optional<Contact> trace(Vec start,Vec end) const {
        const Vec ray=end-start;
        float best=std::numeric_limits<float>::infinity();
        std::size_t index=0;
        for (std::size_t i=0;i<segments.size();++i) {
            const auto& capsule=segments[i];
            if (capsule.radius<=0) continue;
            float time=std::min(circle(start,ray,capsule.a,capsule.radius),
                                circle(start,ray,capsule.b,capsule.radius));
            const Vec axis=capsule.b-capsule.a;
            const float span=length(axis);
            if (span>.001f) {
                const Vec unit=axis*(1/span), across{-unit.y,unit.x};
                float enter=0,leave=1;
                const Vec origin=start-capsule.a;
                if (slab(dot(origin,unit),dot(ray,unit),0,span,enter,leave) &&
                    slab(dot(origin,across),dot(ray,across),-capsule.radius,capsule.radius,enter,leave))
                    time=std::min(time,enter);
            }
            if (time<best) { best=time; index=i; }
        }
        if (best<=1) return Contact{start+ray*best,segments[index].critical,index};
        return {};
    }

private:
    static bool slab(float source,float ray,float low,float high,float& enter,float& leave) {
        if (std::abs(ray)<.0001f) return source>=low && source<=high;
        const float a=(low-source)/ray, b=(high-source)/ray;
        enter=std::max(enter,std::min(a,b));
        leave=std::min(leave,std::max(a,b));
        return enter<=leave;
    }

    static float circle(Vec start,Vec ray,Vec center,float radius) {
        const Vec toStart=start-center;
        const float distance=dot(toStart,toStart)-radius*radius;
        if (distance<=0) return 0;
        const float size=dot(ray,ray), approach=dot(toStart,ray);
        const float discriminant=approach*approach-size*distance;
        if (size>.000001f && approach<0 && discriminant>=0)
            return (-approach-std::sqrt(discriminant))/size;
        return std::numeric_limits<float>::infinity();
    }
};
