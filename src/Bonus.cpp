#include "Bonus.h"
#include "Presentation.h"
static float distanceToSegment(Vec point, Vec start, Vec end) {
    const Vec segment = end - start;
    const float squaredLength = dot(segment, segment);
    const float projection = squaredLength > 0
        ? std::clamp(dot(point - start, segment) / squaredLength, 0.f, 1.f) : 0.f;
    return length(point - (start + segment*projection));
}

const char* Bonus::introTitle() const{
    switch (stage) {
        case 1: return "打酒瓶";
        case 2: return "打瓶不打人";
        case 3: return "一槍打蘋果";
        default: return "打移動靶";
    }
}
const char* Bonus::introBody() const{
    switch (stage) {
        case 1: return "用六發子彈打破六個酒瓶。";
        case 2: return "打酒瓶，打到助手就失敗。";
        case 3: return "只有一槍。打蘋果，別打到助手。";
        default: return "打移動靶。每打中一個靶加 100 分。";
    }
}
void Bonus::reset(int number) {
    stage = number;
    score = shots = hits = 0;
    remaining = 15;
    countdown = 3;
    elapsed = 0;
    finished = started = failed = inside = false;
    targets.clear();
    bullets.clear();
    debris.clear();
    events.clear();
    finishDelay = -1;
    debrisSound = 0;
    player = Character{};
    player.pos = {285,550};
    assistant=Character{};
    assistant.pos=assistantArt::origin;

    if (stage == 1) {
        for (int i = 0; i < 6; ++i) {
            const Vec center{710.f + (i % 3)*125.f, 295.f + (i / 3)*150.f};
            targets.push_back({center, center, {}, 22});
        }
    } else if (stage == 2) {
        for (Vec support : assistantArt::balanceSupports) {
            const Vec center = support - Vec{0,16};
            targets.push_back({center, center, {}, 16});
        }
    } else if (stage == 3) {
        const Vec center = assistantArt::appleSupports[0] - Vec{0,14};
        targets.push_back({center, center, {}, 16});
    } else {
        for (int i = 0; i < 6; ++i) {
            const Vec center{685.f + i*95.f, 222.f + (i % 2)*156.f};
            targets.push_back({center, center, {}, 23, true, 78.f, 1.15f + .1f*i, i*.7f, i % 2 + 1});
        }
    }
}

void Bonus::move(Vec point) {
    const bool hovering = inReadyZone(point);
    if (hovering && !inside && !started && !finished) events.push_back(Event::Ready);
    if (!hovering && inside && !started && !finished) {
        countdown = 3;
        events.push_back(Event::ReadyCancelled);
    }
    inside = hovering;
}

bool Bonus::click(Vec point) {
    if (!started || finished || finishDelay >= 0 || (stage == 3 && shots > 0)) return false;
    if (player.physicalPose && !player.liveMuzzle) return false;
    if (!player.gun.fire()) {
        events.push_back(Event::Empty);
        return false;
    }

    bullets.push_back(launchProjectile(player, true, point));
    ++shots;
    events.push_back(Event::Shot);
    return true;
}

static bool hitsTarget(const BonusTarget& target, int stage, Vec start, Vec end) {
    const Vec a=start-target.pos, b=end-target.pos;
    const auto ellipse = [&](float centerY, float xRadius, float yRadius) {
        const auto local = [&](Vec p) { return Vec{p.x/xRadius,(p.y-centerY)/yRadius}; };
        return distanceToSegment({},local(a),local(b))<=1.f;
    };
    const float r=target.radius;
    if (stage<=2) {
        return ellipse(r*.29f,r*.61f,r*.70f) || ellipse(-r*.59f,r*.27f,r*.37f)
            || ellipse(-r*.22f,r*.43f,r*.38f);
    }
    return stage==3 ? ellipse(0,r*.94f,r*.84f) : distanceToSegment({},a,b)<=r;
}

void Bonus::breakTarget(const BonusTarget& target, Vec direction) {
    const auto material = stage<=2 ? DebrisMaterial::Glass
                        : stage==3 ? DebrisMaterial::Fruit : DebrisMaterial::Wood;
    const int count = stage<=2 ? 26 : 14;
    for(int i=0; i<count; ++i) {
        const Vec start=target.pos+Vec{random(-6.f,6.f),random(-9.f,10.f)};
        const Vec velocity=direction*random(18.f,144.f)+Vec{random(-124.f,91.f),random(-172.f,-19.f)};
        debris.push_back({start,velocity,0,random(.37f,.85f),random(1.3f,4.3f),
                          random(-3.14f,3.14f),random(-14.f,14.f),material});
    }
    events.push_back(material==DebrisMaterial::Glass ? Event::Glass : Event::Impact);
}

void Bonus::updateDebris(float dt) {
    debrisSound=std::max(0.f,debrisSound-dt);
    for(auto& piece:debris) {
        const Vec previous=piece.pos;
        piece.age+=dt;
        piece.vel.y+=495.f*dt;
        piece.pos=piece.pos+piece.vel*dt;
        piece.angle+=piece.spin*dt;
        const auto bounce=[&](float floor) {
            if(piece.vel.y<=0 || previous.y>=floor || piece.pos.y<floor) return;
            piece.pos.y=floor-.3f;
            piece.vel.y *= -.32f;
            piece.vel.x *= .70f;
            piece.spin *= .55f;
            if (debrisSound<=0) {
                events.push_back(Event::GroundImpact);
                debrisSound=.20f;
            }
        };
        if(stage==1 && piece.pos.x>=675 && piece.pos.x<=1000) {
            bounce(317.f);
            bounce(467.f);
        }
        bounce(550.f);
    }
    debris.erase(std::remove_if(debris.begin(),debris.end(),[](const auto& piece) {
        return piece.age>=piece.life;
    }),debris.end());
}

// 獎勵關獨立管理時間、命中與道具碎片，畫面共用決鬥的即時角色姿勢。
void Bonus::update(float dt) {
    player.update(dt);
    if (assistant.physicalPose) {
        assistant.update(dt);
        if (failed && !assistant.alive()) {
            const unsigned supported=stage==2 ? 5 : 1;
            for (unsigned i=0;i<supported;++i) {
                auto& target=targets[i];
                if (!target.active) continue;
                const float floor=assistantArt::origin.y-target.radius;
                target.velocity.y+=720.f*dt;
                target.pos.y=std::min(floor,target.pos.y+target.velocity.y*dt);
                if (target.pos.y==floor) target.velocity.y=0;
            }
        }
    }
    updateDebris(dt);
    if (finished) return;
    if (finishDelay >= 0) {
        finishDelay -= dt;
        if (finishDelay <= 0) finished = true;
        return;
    }
    if (!started) {
        if (!inside) {
            countdown = 3;
            return;
        }
        const int previousSecond = int(std::ceil(countdown));
        countdown = std::max(0.f, countdown - dt);
        if (countdown == 0) {
            started = true;
            events.push_back(Event::Fire);
        } else if (int(std::ceil(countdown)) != previousSecond) {
            events.push_back(Event::Tick);
        }
        return;
    }

    elapsed += dt;
    remaining = std::max(0.f, remaining - dt);
    for (auto& target : targets) {
        if (!target.active || !target.motion) continue;
        const Vec previous = target.pos;
        target.phase += dt*target.speed;
        const float arc = target.motion == 2 ? 34.f*std::sin(target.phase*.93f) : 0.f;
        target.pos = target.anchor + Vec{arc, target.amplitude*std::sin(target.phase)};
        target.velocity = dt > 0 ? (target.pos - previous)*(1/dt) : Vec{};
    }

    for (auto& bullet : bullets) {
        bullet.prev = bullet.pos;
        bullet.pos = bullet.pos + bullet.vel*dt;
        bullet.life -= dt;
        if (bullet.life <= 0) continue;

        for (auto& target : targets) {
            if (!target.active || !hitsTarget(target, stage, bullet.prev, bullet.pos)) continue;
            target.active = false;
            bullet.life = 0;
            ++hits;
            score += stage == 3 ? 100 + int(std::max(0.f, 10 - elapsed)*40) : 100;
            breakTarget(target, bullet.vel*(1.f/length(bullet.vel)));
            break;
        }

        if (bullet.life > 0 && (stage == 2 || stage == 3)) {
            bool assistantHit=false;
            if (assistant.hitPose) {
                if (const auto contact=assistant.hitPose->trace(bullet.prev-assistant.pos,bullet.pos-assistant.pos)) {
                    assistant.hp=0;
                    const auto direction=bullet.vel*(1.f/length(bullet.vel));
                    const float inset=std::clamp(assistant.hitPose->segments[contact->segment].radius*.34f,1.2f,5.f);
                    const auto attachment=assistant.hitPose->attach(contact->segment,contact->point+direction*inset);
                    assistant.marks.push_back({{},contact->critical,0,attachment});
                    assistant.liveImpact={ImpactGrade::Lethal,contact->point+assistant.pos,direction,contact->segment,1};
                    assistant.physicalImpacts.push_back(assistant.liveImpact);
                    assistantHit=true;
                }
            } else
            {
                const auto& zones=stage==2 ? assistantArt::balanceZones : assistantArt::appleZones;
                assistantHit=std::any_of(zones.begin(),zones.end(),[&](const auto& zone) {
                    return distanceToSegment(zone.center,bullet.prev,bullet.pos)<zone.radius;
                });
            }
            if (assistantHit) {
                bullet.life=0;
                failed = true;
                score = 0;
                finished = true;
                events.push_back(Event::Lose);
                return;
            }
        }
        if (bullet.pos.x < 0 || bullet.pos.x > 1280 || bullet.pos.y < 0 || bullet.pos.y > 720)
            bullet.life = 0;
    }

    bullets.erase(std::remove_if(bullets.begin(), bullets.end(), [](const auto& bullet) {
        return bullet.life <= 0;
    }), bullets.end());

    const bool ended = remaining == 0 || player.gun.ammo == 0 || (stage == 3 && shots > 0);
    if (hits == int(targets.size()) || (ended && bullets.empty())) finishDelay = .40f;
}
