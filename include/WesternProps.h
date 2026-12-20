#pragma once
#include "RenderPrimitives.h"
#include "Bonus.h"
#include "CombatEffects.h"
#include <allegro5/allegro.h>

class WesternProps {
public:
    explicit WesternProps(ALLEGRO_BITMAP* atlas = nullptr) : atlas(atlas) {}
    bool available() const { return atlas && al_get_bitmap_width(atlas)==1536 &&
                                     al_get_bitmap_height(atlas)==1024; }

    void drawTarget(const BonusTarget& target, int stage) const {
        const float x=target.pos.x, y=target.pos.y, r=target.radius;
        if (stage<=2) {
            draw(bottle, x-r*.67f, y-r, r*1.34f, r*2);
        } else if (stage==3) {
            draw(apple, x-r, y-r, r*2, r*2);
        } else {
            renderPrimitives::line(x,y-r*2.02f,x,y-r*1.15f, combatEffects::tint(72,54,33,.88f),1.7f);
            draw(targetFace, x-r, y-r*1.20f, r*2, r*2.20f);
        }
    }

    void revolver(Vec hand, float direction, float opacity) const {
        const float facing=std::cos(direction)>=0 ? 1.f : -1.f;
        const ALLEGRO_TRANSFORM old=*al_get_current_transform();
        ALLEGRO_TRANSFORM sprite;
        al_identity_transform(&sprite);
        al_translate_transform(&sprite, revolverImage.x-gripX, revolverImage.y-gripY);
        al_scale_transform(&sprite, gunScale, gunScale*facing);
        al_rotate_transform(&sprite, direction);
        al_translate_transform(&sprite, hand.x, hand.y);
        al_compose_transform(&sprite,&old);
        al_use_transform(&sprite);
        al_draw_tinted_bitmap_region(atlas, combatEffects::tint(255,255,255,opacity),
                                     revolverImage.x,revolverImage.y,revolverImage.w,revolverImage.h,0,0,0);
        al_use_transform(&old);
    }

    void muzzleHousing(Vec front,float radius) const {
        if (!available()) return;
        const auto& source=revolverImage;
        const auto light=combatEffects::tint(213,184,149,1);
        const auto shade=combatEffects::tint(134,112,92,1);
        const std::array<ALLEGRO_VERTEX,4> pose{{
            {front.x-radius*1.35f,front.y+radius*.27f,0,source.x,source.y,shade},
            {front.x+radius*.33f,front.y-radius*.79f,0,source.x+source.w,source.y,light},
            {front.x+radius*.40f,front.y+radius*.65f,0,source.x+source.w,source.y+source.h,light},
            {front.x-radius*.86f,front.y+radius*2.31f,0,source.x,source.y+source.h,shade}
        }};
        renderPrimitives::prim(pose.data(),nullptr,atlas,0,4,ALLEGRO_PRIM_TRIANGLE_FAN);
    }

private:
    struct Region { float x,y,w,h; };
    static constexpr Region bottle{257,6,257,493}, apple{966,104,360,367};
    static constexpr Region targetFace{148,511,461,511}, revolverImage{767,594,747,372};
    static constexpr float gripX=976.f, gripY=736.f, gunScale=31.f/(1505.f-gripX);
    ALLEGRO_BITMAP* atlas;

    void draw(Region source, float x,float y,float w,float h) const {
        al_draw_scaled_bitmap(atlas,source.x,source.y,source.w,source.h,x,y,w,h,0);
    }
};

namespace westernProps {
inline void rack() {
    using combatEffects::tint;
    const auto board=[](float x,float y,float w,float h) {
        renderPrimitives::filled_rectangle(x+3,y+2,x+w+3,y+h+3,tint(48,32,20,.62f));
        renderPrimitives::filled_rectangle(x,y,x+w,y+h,tint(103,65,37,1.f));
        renderPrimitives::line(x+1,y+1,x+w-1,y+1,tint(187,128,73,.95f),2.f);
        renderPrimitives::line(x+1,y+h-2,x+w-1,y+h-2,tint(60,37,21,.9f),1.f);
        const bool horizontal = w>h;
        for (int i=0;i<17;++i) {
            const float length=10.f+(i*21%34);
            const float run=(i*71%299)/299.f*((horizontal?w:h)-length);
            const float across=2.f+(i*13%19)/19.f*((horizontal?h:w)-3.f);
            const Vec start=horizontal ? Vec{x+run,y+across} : Vec{x+across,y+run};
            const Vec end=start+(horizontal ? Vec{length,0} : Vec{0,length});
            renderPrimitives::line(start.x,start.y,end.x,end.y,tint(64,39,25,.31f),.75f);
        }
    };
    board(681,320,10,230);
    board(987,320,10,230);
    for (float y : {317.f,467.f}) {
        board(670,y,331,10);
        for (float x : {685.f,991.f}) renderPrimitives::filled_circle(x,y+5,1.45f,tint(47,37,27,.94f));
    }
}
inline void debris(const TargetDebris& piece) {
    using combatEffects::tint;
    const float fade=std::clamp((piece.life-piece.age)/.21f,0.f,1.f);
    const Vec axis{std::cos(piece.angle),std::sin(piece.angle)};
    const Vec side{-axis.y,axis.x};
    const Vec a=piece.pos-axis*piece.size;
    const Vec b=piece.pos+axis*(piece.size*1.35f);
    const Vec c=piece.pos+side*(piece.size*.75f);
    if(piece.material==DebrisMaterial::Glass) {
        renderPrimitives::filled_triangle(a.x,a.y,b.x,b.y,c.x,c.y,tint(91,125,87,.88f*fade));
        renderPrimitives::line(a.x,a.y,b.x,b.y,tint(245,237,181,.90f*fade),1.15f);
        renderPrimitives::line(b.x,b.y,c.x,c.y,tint(196,221,160,.60f*fade),.85f);
    } else {
        const bool wood=piece.material==DebrisMaterial::Wood;
        renderPrimitives::filled_triangle(a.x,a.y,b.x,b.y,c.x,c.y,
            wood ? tint(162,112,64,fade) : tint(167,63,36,fade));
        renderPrimitives::line(a.x,a.y,b.x,b.y,
            wood ? tint(226,189,122,.67f*fade) : tint(242,202,128,.80f*fade),1.f);
    }
}
}
