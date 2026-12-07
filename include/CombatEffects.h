#pragma once
#include "RenderPrimitives.h"
#include "Duel.h"
#include <allegro5/allegro_primitives.h>

namespace combatEffects {

inline ALLEGRO_COLOR tint(int r, int g, int b, float opacity) {
    return al_premul_rgba(r, g, b, static_cast<unsigned char>(255.f*std::clamp(opacity, 0.f, 1.f)));
}

inline void projectile(const Projectile& p) {
    const float speed = length(p.vel);
    if (speed < 1.f) return;
    const Vec axis = p.vel*(1.f/speed);
    const Vec side{-axis.y, axis.x};
    const float distance = std::min(23.f, length(p.pos - p.prev));
    if (distance > 0) {
        const Vec tail = p.pos - axis*distance;
        const Vec mid = p.pos - axis*(distance*.44f);
        renderPrimitives::line(tail.x, tail.y, mid.x, mid.y, tint(204, 172, 121, .30f), 1.f);
        renderPrimitives::line(mid.x, mid.y, p.pos.x, p.pos.y, tint(233, 204, 154, .66f), 1.45f);
    }
    const Vec rear = p.pos - axis*4.6f, nose = p.pos + axis*2.4f;
    const Vec outer = rear + side*1.6f, inner = rear - side*1.6f;
    renderPrimitives::filled_triangle(outer.x, outer.y, inner.x, inner.y, nose.x, nose.y,
                            tint(78, 60, 45, .93f));
    renderPrimitives::line(outer.x, outer.y, nose.x, nose.y, tint(252, 230, 193, .94f), 1.25f);
}

inline void muzzle(const Character& character) {
    for (const auto& effect : character.muzzleEffects) {
        const Vec side{-effect.direction.y, effect.direction.x};
        const float age = effect.age;
        for (int i = 0; i < 4; ++i) {
            const float time = age - i*.018f;
            if (time <= 0.f) continue;
            const Vec position = effect.origin + effect.direction*(5.f + time*(30.f+i*9.f))
                               + side*(float(i)-1.5f)*time*22.f + Vec{0, -time*21.f};
            const float fade = std::max(0.f, 1.f - age/ShotEffect::duration);
            const float radius = 2.2f + time*20.f;
            renderPrimitives::filled_ellipse(position.x, position.y, radius, radius*.77f, tint(162, 150, 133, .14f*fade));
            renderPrimitives::filled_ellipse(position.x, position.y, radius*.66f, radius*.51f, tint(190, 177, 154, .15f*fade));
        }
        constexpr float sparkAngles[] = {-.58f,.32f,-.15f,.55f,-.38f,.16f,.04f,-.73f,.70f};
        for (int i=0;i<9;++i) {
            const float lifetime=.086f+(i%4)*.025f;
            if (age>=lifetime) continue;
            const float angle=sparkAngles[i];
            const Vec heading=effect.direction*std::cos(angle)+side*std::sin(angle);
            const float speed=151.f+i*21.f;
            const Vec tip=effect.origin+heading*(6.f+age*speed)+Vec{0,160.f*age*age};
            const Vec tail=tip-heading*(3.f+speed*.018f);
            const float fade=1-age/lifetime;
            renderPrimitives::line(tail.x,tail.y,tip.x,tip.y,tint(255,136,39,fade*.83f),1.6f);
            renderPrimitives::filled_circle(tip.x,tip.y,1.35f*fade,tint(255,233,166,fade));
        }
        constexpr float flashDuration = .067f;
        if (age >= flashDuration) continue;
        const float strength = 1 - age/flashDuration;
        const Vec glow = effect.origin + effect.direction*5.f;
        const Vec tip = effect.origin + effect.direction*(26.f*strength + 5.f);
        const Vec a = glow + side*(5.f*strength), b = glow - side*(4.f*strength);
        renderPrimitives::filled_circle(glow.x, glow.y, 18.f*strength, tint(255,162,67,.25f*strength));
        renderPrimitives::filled_circle(glow.x, glow.y, 5.f*strength, tint(255,213,121,.65f*strength));
        renderPrimitives::filled_triangle(a.x, a.y, b.x, b.y, tip.x, tip.y, tint(255, 156, 60, .77f*strength));
        renderPrimitives::filled_triangle(glow.x + side.x*2.8f, glow.y + side.y*2.8f,
                                glow.x - side.x*2.2f, glow.y - side.y*2.2f,
                                tip.x, tip.y, tint(255, 237, 192, .92f*strength));
    }
}

inline void clothMark(Vec p,const Wound& wound) {
    const float seed=std::sin(wound.pos.x*.137f+wound.pos.y*.091f)*5.1f;
    const float base=wound.critical ? 6.6f : 5.5f;
    const float radius=base*(1.f+.33f*(1.f-std::exp(-wound.age*.5f)));
    const auto edge=[&](float angle) {
        const float reach=radius*(.79f+.14f*std::sin(3*angle+seed)+.07f*std::sin(5*angle-seed));
        return p+Vec{std::cos(angle)*reach,std::sin(angle)*reach*.73f};
    };
    for (int i=0;i<9;++i) {
        const auto a=edge(i*.698132f),b=edge((i+1)*.698132f);
        renderPrimitives::filled_triangle(p.x,p.y,a.x,a.y,b.x,b.y,tint(91,17,13,.79f));
    }
    renderPrimitives::filled_ellipse(p.x,p.y,base*.35f,base*.24f,tint(38,8,7,.84f));
}

inline void particle(const Particle& p) {
    const float age = 1.f - p.life/p.duration;
    if (p.kind == ParticleKind::GroundDust) {
        renderPrimitives::filled_ellipse(p.pos.x, p.pos.y, p.size*(1.9f+age), p.size*(.6f+age),
                              tint(175,128,78,.26f*(1-age)));
        renderPrimitives::filled_ellipse(p.pos.x-1,p.pos.y+.7f,p.size*1.22f,p.size*.77f,
                              tint(215,174,113,.29f*(1-age)));
        return;
    }
    if (p.kind == ParticleKind::ClothDust) {
        renderPrimitives::filled_ellipse(p.pos.x, p.pos.y, p.size*(1+age), p.size*.74f,
                               tint(138, 119, 97, .23f*(1-age)));
        return;
    }
    if (p.kind==ParticleKind::BloodMist) {
        const float radius=p.size*(.67f+age*.95f);
        const float opacity=(1.f-age)*(1.f-age);
        renderPrimitives::filled_ellipse(p.pos.x,p.pos.y,radius*1.37f,radius*.76f,tint(123,16,15,.36f*opacity));
        renderPrimitives::filled_ellipse(p.pos.x,p.pos.y,radius*.80f,radius*.49f,tint(164,24,19,.49f*opacity));
        return;
    }
    const float trail = std::min(12.f, length(p.vel)*.025f);
    const float speed = std::max(1.f, length(p.vel));
    const Vec end = p.pos - p.vel*(trail/speed);
    renderPrimitives::line(end.x, end.y, p.pos.x, p.pos.y, tint(111, 14, 13, .82f), p.size*.89f);
    renderPrimitives::filled_circle(p.pos.x, p.pos.y, p.size*.72f, tint(163,25,21,.94f));
    if(p.size>2.f) renderPrimitives::filled_circle(p.pos.x-.4f,p.pos.y-.55f,.59f,tint(215,57,45,.72f));
}

inline void stain(const GroundStain& s) {
    const float size=s.radius*(1.f+s.spread*(1.f-std::exp(-s.age*1.85f)));
    renderPrimitives::filled_ellipse(s.pos.x,s.pos.y,size*1.38f,size*.53f,tint(52,15,12,.63f));
    renderPrimitives::filled_ellipse(s.pos.x+s.smear,s.pos.y-.25f,size*.91f,size*.38f,tint(79,16,15,.79f));
    if (s.spread>0) {
        renderPrimitives::filled_ellipse(s.pos.x-size*.44f,s.pos.y-1,size*.81f,size*.31f,tint(95,19,15,.61f));
        renderPrimitives::line(s.pos.x-size*.35f,s.pos.y-size*.13f,s.pos.x-size*.07f,s.pos.y-size*.18f,
                     tint(152,46,35,.43f),1.15f);
    }
}
}
