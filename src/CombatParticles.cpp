#include "CombatParticles.h"
#include <algorithm>

void CombatParticles::impact(Vec clothPoint,Vec direction,bool critical,float groundY,float intensity) {
    const Vec normal{-direction.y, direction.x};
    for (int i=0;i<int((critical ? 37 : 24)*intensity);++i) {
        const float duration = random(.57f, 1.06f);
        const bool splash=i%5==0;
        const float speed=splash ? random(-172.f,-46.f) : random(94.f,302.f);
        const float fan=splash ? 105.f : 76.f;
        const Vec velocity = direction*speed + normal*random(-fan,fan) + Vec{0,random(-119.f,32.f)};
        particles.push_back({clothPoint, velocity, duration, duration,
                             random(.92f, critical ? 3.55f : 2.73f),
                             groundY + random(-12.f, 15.f), ParticleKind::Blood});
    }
    for (int i=0;i<int((critical ? 12 : 7)*intensity);++i) {
        const float duration=random(.18f,.36f);
        const Vec velocity=direction*random(50.f,152.f)+normal*random(-63.f,63.f);
        particles.push_back({clothPoint+normal*random(-3.f,3.f),velocity,duration,duration,random(2.9f,6.5f),
                             groundY,ParticleKind::BloodMist});
    }
    for (int i=0;i<int(6*intensity);++i) {
        const float duration = random(.18f, .36f);
        particles.push_back({clothPoint, {random(-46.f, 46.f), random(-36.f, 7.f)},
                             duration, duration, random(1.f, 2.8f), groundY, ParticleKind::ClothDust});
    }
}

void CombatParticles::dust(Vec point, float direction, int amount) {
    for(int i=0; i<amount; ++i) {
        const float duration = random(.21f,.46f);
        const Vec velocity{direction*random(12.f,85.f)+random(-37.f,37.f), random(-65.f,-13.f)};
        particles.push_back({point, velocity, duration, duration, random(1.2f,4.8f),
                             point.y, ParticleKind::GroundDust});
    }
}

void CombatParticles::update(float dt) {
    for(auto& stain:groundStains) stain.age+=dt;
    for (auto& p : particles) {
        const Vec previous = p.pos;
        p.pos = p.pos + p.vel*dt;
        p.life -= dt;
        const bool blood = p.kind == ParticleKind::Blood;
        p.vel.x *= std::max(0.f, 1 - dt*(blood ? 2.f : 1.1f));
        p.vel.y += (blood ? 700.f : -24.f)*dt;
        if (!blood || p.pos.y < p.groundY || previous.y >= p.groundY) continue;

        const float fraction = (p.groundY - previous.y)/(p.pos.y - previous.y);
        const float x = previous.x + (p.pos.x - previous.x)*fraction;
        if (groundStains.size() < 324)
            groundStains.push_back({{x, p.groundY}, p.size*1.45f, p.vel.x*.004f});
        p.life = 0;
    }
    particles.erase(std::remove_if(particles.begin(), particles.end(), [](const auto& p) {
        return p.life <= 0;
    }), particles.end());
}
void CombatParticles::reset() {
    particles.clear();
    groundStains.clear();
}

void CombatParticles::groundBlood(Vec point,float direction) {
    groundStains.push_back({point,8.6f,direction*1.85f,0,1.48f});
}

void CombatParticles::groundedHit(Vec point,Vec direction,float groundY) {
    constexpr float duration=.30f;
    for (int i=0;i<5;++i)
        particles.push_back({point,direction*random(35.f,115.f)+Vec{0,random(-72.f,-28.f)},
                             duration,duration,random(1.1f,2.45f),groundY,ParticleKind::Blood});
}
