#pragma once

#include "RenderPrimitives.h"
#include "WesternProps.h"
#include <allegro5/allegro.h>
#include <array>
#include <memory>

namespace finalVisual {
using combatEffects::tint;
inline constexpr Vec impact{640,312};
inline constexpr float turn=6.28318530718f;

inline void casing(Vec p, float scale, bool endOn) {
    const auto color=[](int r,int g,int b){return al_map_rgb(r,g,b);};
    if (endOn) {
        renderPrimitives::filled_circle(p.x,p.y,19*scale,color(38,28,18));
        renderPrimitives::filled_circle(p.x-1.2f*scale,p.y-1.4f*scale,17.4f*scale,color(152,105,48));
        renderPrimitives::filled_circle(p.x,p.y,14.1f*scale,color(199,153,81));
        renderPrimitives::circle(p.x,p.y,13.2f*scale,color(113,73,32),1.4f*scale);
        renderPrimitives::arc(p.x,p.y,15.7f*scale,3.4f,2.f,color(244,209,146),2.2f*scale);
        renderPrimitives::filled_circle(p.x,p.y,5.4f*scale,color(96,66,37));
        renderPrimitives::filled_circle(p.x-.8f*scale,p.y-1.f*scale,3.7f*scale,color(185,155,103));
        return;
    }
    const float x=p.x,y=p.y,s=scale;
    renderPrimitives::filled_rounded_rectangle(x-8*s,y-6*s,x+8*s,y+17*s,1.5f*s,1.5f*s,color(166,118,55));
    renderPrimitives::filled_triangle(x-8*s,y-5*s,x,y-20*s,x+8*s,y-5*s,color(138,93,67));
    renderPrimitives::filled_triangle(x-6*s,y-6*s,x,y-18*s,x-1*s,y-5*s,color(219,160,106));
    renderPrimitives::line(x-5*s,y-5*s,x-5*s,y+14*s,color(241,194,116),2*s);
    renderPrimitives::line(x-9*s,y+16*s,x+9*s,y+16*s,color(102,69,35),2.2f*s);
}

inline void barrel(float zoom, float recoil, const WesternProps& props) {
    const float radius=58.f+56.f*zoom;
    const Vec p=impact+Vec{recoil*8,-recoil*21};
    renderPrimitives::filled_ellipse(p.x-radius*.35f,p.y+radius*1.08f,radius*1.42f,radius*.60f,tint(0,0,0,.44f));
    props.muzzleHousing(p,radius);
    renderPrimitives::filled_rounded_rectangle(p.x-radius*.22f,p.y-radius*1.16f,p.x+radius*.04f,
                                    p.y-radius*.77f,3,3,tint(37,36,33,1));
    renderPrimitives::line(p.x-radius*.21f,p.y-radius*1.12f,p.x+radius*.025f,p.y-radius*1.11f,
                 tint(201,174,141,.65f),2.f);
    renderPrimitives::filled_circle(p.x,p.y,radius,tint(22,23,25,1));
    renderPrimitives::filled_circle(p.x-3,p.y-4,radius*.93f,tint(79,76,69,1));
    renderPrimitives::filled_circle(p.x,p.y,radius*.84f,tint(32,33,32,1));
    renderPrimitives::arc(p.x,p.y,radius*.91f,3.35f,2.55f,tint(203,185,152,.85f),6);
    renderPrimitives::arc(p.x,p.y,radius*.89f,.10f,2.68f,tint(13,13,14,1),7);
    renderPrimitives::filled_circle(p.x,p.y,radius*.70f,tint(8,9,10,1));
    renderPrimitives::circle(p.x,p.y,radius*.68f,tint(112,101,85,.53f),2.5f);
    renderPrimitives::filled_circle(p.x,p.y+2,radius*.56f,tint(2,3,5,1));
    renderPrimitives::arc(p.x,p.y,radius*.55f,3.40f,1.58f,tint(116,97,77,.4f),2.6f);
    for (int i=0;i<30;++i) {
        const float angle=i*turn/30.f+std::sin(i*9.27f)*.07f;
        const float streak=radius*(.77f+.10f*std::sin(i*7.17f));
        const Vec axis{std::cos(angle),std::sin(angle)};
        const Vec point=p+axis*streak,end=p+axis*(streak+radius*.075f);
        renderPrimitives::line(point.x,point.y,end.x,end.y,tint(154,141,120,.17f),1.f);
    }
}

inline void discharge(float time) {
    const float white=std::clamp(1.f-time/.093f,0.f,1.f);
    const Vec p=impact;
    if (white>0) {
        renderPrimitives::filled_rectangle(0,0,1280,720,tint(244,160,75,.23f*white));
        for(int i=0;i<7;++i) {
            const float radius=(66.f+i*22.f)*white+20;
            renderPrimitives::filled_ellipse(p.x+i*2.f,p.y-i*.9f,radius*1.10f,radius*.69f,
                                  tint(255,108+i*6,31+i*3,.109f*white));
        }
        for(int i=0;i<13;++i) {
            const float a=i*2.399963f+.12f;
            const float length=(87.f+(i*101)%165)*white;
            const Vec axis{std::cos(a),std::sin(a)}, side{-axis.y,axis.x};
            const Vec tip=p+axis*length,left=p+axis*21.f+side*(9.f+i%4*6.f),
                      right=p+axis*18.f-side*(13.f+i%3*5.f);
            renderPrimitives::filled_triangle(left.x,left.y,right.x,right.y,tip.x,tip.y,tint(255,175,62,.58f*white));
        }
        renderPrimitives::filled_ellipse(p.x+4,p.y-2,37+48*white,29+35*white,tint(255,232,194,.92f*white));
        renderPrimitives::filled_ellipse(p.x-5,p.y+3,18+32*white,14+26*white,tint(255,248,224,.85f*white));
    }
    for(int i=0;i<35;++i) {
        const float a=i*2.399963f, speed=156+(i*131)%430;
        const Vec axis{std::cos(a),std::sin(a)};
        const Vec tip=p+axis*(30.f+speed*time);
        const Vec tail=tip-axis*(10.f+i%6*3.f);
        const float fade=std::clamp(1-time/.26f,0.f,1.f);
        renderPrimitives::line(tail.x,tail.y,tip.x,tip.y,tint(243,135,51,.73f*fade),2.2f);
        renderPrimitives::filled_circle(tip.x,tip.y,1.8f,tint(255,221,156,.88f*fade));
    }
}

class Glass {
public:
    void reset() { plate.reset(); }
    void capture() {
        if (plate) return;
        auto* source=al_get_target_bitmap();
        int x=0,y=0,w=0,h=0;
        al_get_clipping_rectangle(&x,&y,&w,&h);
        if (x==0 && y==0 && w==al_get_bitmap_width(source) && h==al_get_bitmap_height(source)) {
            plate.reset(al_clone_bitmap(source));
        } else {
            const std::unique_ptr<ALLEGRO_BITMAP,decltype(&al_destroy_bitmap)> view(
                al_create_sub_bitmap(source,x,y,w,h),al_destroy_bitmap);
            if (view) plate.reset(al_clone_bitmap(view.get()));
        }
    }

    void draw(float time, ALLEGRO_BITMAP* fallback) const {
        auto* photo=plate ? plate.get() : fallback;
        if (!photo) return;
        const float width=al_get_bitmap_width(photo), height=al_get_bitmap_height(photo);
        const float motion=std::max(0.f,time-.10f);
        const float fade=std::clamp(1.f-(time-.60f)*.85f,.19f,1.f);
        for(const auto& shard:sheet()) {
            const float angle=shard.spin*motion;
            const float cosine=std::cos(angle), sine=std::sin(angle);
            const float pitch=std::cos(motion*shard.spin*.77f);
            const float perspective=1+motion*shard.depth;
            const Vec displacement=shard.velocity*motion + Vec{0,335.f*motion*motion};
            std::array<ALLEGRO_VERTEX,3> face{};
            for(int i=0;i<3;++i) {
                const Vec origin=shard.points[i], relative=origin-shard.center;
                const Vec rotated{cosine*relative.x-sine*relative.y,
                                  (sine*relative.x+cosine*relative.y)*pitch};
                const Vec position=shard.center+displacement+rotated*perspective;
                face[i]={position.x,position.y,0,origin.x*width/1280.f,origin.y*height/720.f,
                         tint(222+shard.glint,225+shard.glint,233+shard.glint,fade)};
            }
            renderPrimitives::prim(face.data(),nullptr,photo,0,3,ALLEGRO_PRIM_TRIANGLE_LIST);
            const float opacity=fade*(.35f+.44f*std::exp(-time*3.4f));
            renderPrimitives::line(face[0].x,face[0].y,face[1].x,face[1].y,tint(199,219,220,opacity),1.3f);
            renderPrimitives::line(face[1].x,face[1].y,face[2].x,face[2].y,tint(119,153,161,opacity*.62f),.85f);
        }
        const float burst=std::clamp(1-time/.30f,0.f,1.f);
        renderPrimitives::filled_circle(impact.x,impact.y,21+82*time,tint(255,200,145,.62f*burst));
        renderPrimitives::circle(impact.x,impact.y,30+230*time,tint(218,230,219,.57f*burst),3.7f);
        discharge(time+.105f);
    }

private:
    struct Shard {
        std::array<Vec,3> points;
        Vec center,velocity;
        float spin,depth;
        int glint;
    };
    std::unique_ptr<ALLEGRO_BITMAP,decltype(&al_destroy_bitmap)> plate{nullptr,al_destroy_bitmap};

    static const std::array<Shard,160>& sheet() {
        static const auto shards=[] {
            constexpr int n=32;
            std::array<Shard,n*5> result{};
            std::array<Vec,n> inner{}, middle{}, edge{};
            for(int i=0;i<n;++i) {
                const float angle=i*turn/n+.043f*std::sin(i*5.17f);
                const Vec ray{std::cos(angle),std::sin(angle)};
                const float horizontal=(ray.x>=0 ? 1280-impact.x : impact.x)/std::max(.00001f,std::abs(ray.x));
                const float vertical=(ray.y>=0 ? 720-impact.y : impact.y)/std::max(.00001f,std::abs(ray.y));
                const float reach=std::min(horizontal,vertical);
                inner[i]=impact+ray*(53.f+(i*51)%82);
                middle[i]=impact+ray*(reach*(.43f+float((i*31)%23)*.009f));
                edge[i]=impact+ray*reach;
            }
            int out=0;
            const auto add=[&](Vec a,Vec b,Vec c) {
                const Vec center=(a+b+c)*(1.f/3.f);
                const Vec radial=center-impact;
                const Vec axis=radial*(1.f/std::max(1.f,length(radial)));
                const Vec velocity=axis*(72.f+float((out*77)%278));
                const float spin=(out%2 ? 1.f : -1.f)*(.4f+float((out*23)%29)*.065f);
                result[out]={{a,b,c},center,velocity,spin,.10f+float(out%6)*.037f,out%20};
                ++out;
            };
            for(int i=0;i<n;++i) {
                const int j=(i+1)%n;
                add(impact,inner[i],inner[j]);
                add(inner[i],middle[i],inner[j]);
                add(inner[j],middle[i],middle[j]);
                add(middle[i],edge[i],edge[j]);
                add(middle[i],edge[j],middle[j]);
            }
            return result;
        }();
        return shards;
    }
};
}
