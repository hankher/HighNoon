#include "Duel.h"
#include "Presentation.h"


void Character::react(Vec direction, float height, bool critical) {
    reactionLayer.hit(direction,height,critical,false);
    const float fatigue=damageState.fatigue();
    reactionLayer.setFatigue(fatigue);
    const float horizontal = std::clamp(direction.x, -1.f, 1.f);
    const float leverage = std::clamp((height - 82.f)/110.f, -.52f, 1.f);
    if (stepAge>=.25f) {
        stepStart=pos.x;
        stepAge=0;
    }
    bodySpeed = std::clamp(bodySpeed + horizontal*(critical ? 147.f : 108.f)*(1.f+.20f*fatigue), -185.f, 185.f);
    angularSpeed += horizontal*(critical ? 5.3f : 3.8f)*leverage;
    tilt = std::clamp(tilt + horizontal*.065f*leverage, -.70f, .70f);
    impactLift = std::clamp(direction.y*3.f, -3.f, 3.f);
    twist=std::clamp(twist+horizontal*(critical ? .53f : .36f)*(height>127.f ? 1.f : -.75f),-.76f,.76f);
    hit = 1;
}

void Character::update(float dt) {
    gun.update(dt);
    for(auto& wound:marks) wound.age+=dt;
    for (auto& effect : muzzleEffects) effect.age += dt;
    muzzleEffects.erase(std::remove_if(muzzleEffects.begin(), muzzleEffects.end(), [](const auto& effect) {
        return effect.age >= ShotEffect::duration;
    }), muzzleEffects.end());
    recoil = std::max(0.f, recoil - dt*5.8f);
    hit = std::max(0.f, hit - dt*3.7f);
    if (physicalPose) return;
    if (!ragdoll.active) {
        stepAge += dt;
        pos.x = std::clamp(pos.x + bodySpeed*dt, 123.f, 1157.f);
        bodySpeed *= std::exp(-(alive() ? 6.1f : 2.3f)*dt);
        angularSpeed += ((alive() ? -31.f : -5.f)*tilt - 5.3f*angularSpeed)*dt;
        tilt = std::clamp(tilt + angularSpeed*dt, -.72f, .72f);
        impactLift *= std::exp(-10.f*dt);
        if (!alive()) {
            knockdownTime += dt;
            if (knockdownTime >= .115f) {
                const float facing = playerSide ? 1.f : -1.f;
                ragdoll.startFromImpact(tilt*.8f*facing, bodySpeed*1.11f*facing,
                                        angularSpeed*.62f*facing, impactLift*2.f,twist*facing);
            }
        }
    }
    if (ragdoll.active) {
        fall = std::min(1.f, fall + dt*1.6f);
        ragdoll.step(dt);
    }
}

void Duel::reset(int level) {
    round = level;
    result = {};
    player = Character{};
    enemy = Character{};
    player.pos = {285,550};
    enemy.pos = {990,550};
    const float spacing=viewProgress()*72.f;
    player.pos.x-=spacing;
    enemy.pos.x+=spacing;
    enemy.appearance = level;
    enemy.playerSide = false;
    enemy.gun.cycle = weaponProfile(level, false).cooldown;

    bullets.clear();
    effects.reset();
    events.clear();
    feedback = {};
    state = State::Waiting;
    countdown = 3;
    enemyTimer = opponentRecovery = 0;
    opponentTracking = false;
    pendingRealtimeTrigger=false;
    resolve = elapsed = motionDt = 0;
    shots = hits = 0;
    inside = false;
}

void Duel::move(Vec point) {
    mouse = point;
    inside = inReadyZone(point);
    if (!inside && state == State::Countdown) {
        state = State::Waiting;
        countdown = 3;
        events.push_back(Event::ReadyCancelled);
    }
}

void Duel::shoot(Character& c, Vec target, bool own, bool steadyAim) {
    if (c.physicalPose && !c.liveMuzzle) return;
    const bool finalShot=!c.alive() && c.finalTrigger.due() && c.liveMuzzle;
    if ((!c.alive() && !finalShot) || !c.gun.fire()) return;
    if (finalShot) {
        c.firedLast=c.finalTrigger.phase;
        c.finalTrigger.spend();
    }
    bullets.push_back(launchProjectile(c, own, target, steadyAim));
    bullets.back().finalShot=finalShot;
    feedback.shot(feel.shotShake);
    const auto style = weaponProfile(c.appearance, own).visual.style;
    events.push_back(style==WeaponStyle::Nickel ? Event::ShotNickel : style==WeaponStyle::Brass ?
                     Event::ShotBrass : Event::Shot);
    if (own && state == State::Fighting && enemy.alive()) ++shots;
}
void Duel::click() {
    if (!canShoot()) return;
    if (!player.alive() && player.finalTrigger.active()) {
        player.finalTrigger.requested=true;
        return;
    }
    if (player.livePose && !player.aiWeaponReady) {
        pendingRealtimeTrigger=true;
        return;
    }
    if (player.gun.ammo == 0) {
        events.push_back(Event::Empty);
        return;
    }
    shoot(player, aimPoint(), true);
}
void Duel::impact(Character& c, Vec point, Vec direction, bool own, bool critical, std::optional<std::size_t> segment) {
    c.hp = std::max(0.f, c.hp - (critical ? 68.f : 34.f));
    // Put the cloth mark inside the silhouette, just past the outer hit volume.
    const float inset=segment && c.hitPose ? std::clamp(c.hitPose->segments[*segment].radius*.34f,1.2f,5.f) :
                      critical ? 24.f : 18.f;
    const Vec clothPoint = point + direction*inset;
    Wound wound{characterArt(c,own).local(clothPoint),critical,0,{}};
    if (segment && c.hitPose) wound.attachment=c.hitPose->attach(*segment,clothPoint-c.pos);
    c.marks.push_back(wound);
    c.damageState.noteHit(critical,segment.value_or(critical ? 0 : 1),!c.alive());
    c.react(direction, c.pos.y-point.y, critical);
    if (c.livePose) {
        const auto zone=segment.value_or(1);
        const auto damageZone=zone==CharacterHitPose::Neck ? 1 : zone;
        c.liveImpact={LiveImpact::gradeHit(critical,!c.alive(),c.hp,damageZone),point,direction,zone,c.liveImpact.sequence+1};
        if (c.physicalPose) c.physicalImpacts.push_back(c.liveImpact);
        if (!c.alive()) armFinalTrigger(c,own);
    }
    if (!own)
        opponentRecovery=std::max(opponentRecovery,enemyProfile(round,difficulty).recovery*
                                  weaponProfile(c.appearance,false).recovery*(critical ? 1.25f : 1.f));
    float intensity=critical ? 1.16f : segment && CharacterHitPose::isLeg(*segment) ? .77f : 1.f;
    if (c.livePose) intensity=c.liveImpact.intensity();
    feedback.impact(point,!c.alive(),feel,intensity);
    events.push_back(Event::Impact);

    effects.impact(clothPoint,direction,critical,c.pos.y,feel.particles);
}

void Duel::armFinalTrigger(Character& actor,bool own) {
    if (!actor.liveMuzzle || !actor.liveGunHeld || actor.gun.ammo==0 || actor.liveImpact.grade==ImpactGrade::HeadshotKill ||
        actor.liveImpact.segment==4 || (!actor.aiWeaponReady && actor.gun.ammo==6)) return;
    const float tier=float(static_cast<int>(difficulty));
    const bool diagnostic=!own && finalTriggerDiagnostic!=FinalTriggerPhase::Inactive;
    if (!own && !diagnostic && random(0,1)>.22f+.23f*tier+.015f*(round-1)) return;
    const float choice=own ? 0 : random(0,1);
    const auto phase=diagnostic ? finalTriggerDiagnostic : choice<.21f ? FinalTriggerPhase::Triggering :
                     choice<.74f ? FinalTriggerPhase::Falling : FinalTriggerPhase::Ground;
    const float delay=own ? .045f : phase==FinalTriggerPhase::Triggering ? .09f : .26f;
    actor.finalTrigger.begin(own ? 1.38f : 1.28f+.10f*tier,delay,!own,phase);
}

void Duel::updateFinalTrigger(Character& actor,bool own,float dt) {
    auto& trigger=actor.finalTrigger;
    if (!trigger.active()) return;
    trigger.advance(dt,actor.visualGround.has_value(),actor.liveGunHeld && actor.gun.ammo>0);
    if (trigger.due()) shoot(actor,{},own);
}

static bool intersects(Vec start, Vec end, Vec minimum, Vec maximum, Vec* contact) {
    const Vec delta = end - start;
    float enter = 0, exit = 1;
    for (const bool vertical : {false, true}) {
        const float origin = vertical ? start.y : start.x;
        const float speed = vertical ? delta.y : delta.x;
        const float low = vertical ? minimum.y : minimum.x;
        const float high = vertical ? maximum.y : maximum.x;
        if (std::abs(speed) < .00001f) {
            if (origin < low || origin > high) return false;
            continue;
        }
        float near = (low - origin) / speed;
        float far = (high - origin) / speed;
        if (near > far) std::swap(near, far);
        enter = std::max(enter, near);
        exit = std::min(exit, far);
        if (enter > exit) return false;
    }
    if (contact) *contact = start + delta*enter;
    return true;
}

void Duel::update(float wallTime) {
    const float dt = motionDt = feedback.advance(wallTime, feel);
    const float frozenTime = std::max(0.f, wallTime - dt);
    player.gun.update(frozenTime);
    enemy.gun.update(frozenTime);
    if (dt <= 0) return;

    player.update(dt);
    enemy.update(dt);
    updateLanding(player, dt);
    updateLanding(enemy, dt);
    updateFireState(dt);
    if (state==State::Resolving) {
        updateFinalTrigger(player,true,dt);
        updateFinalTrigger(enemy,false,dt);
    }
    updateProjectiles(dt);
    effects.update(dt);
    updateSettlement(dt);
}

void Duel::updateLanding(Character& actor, float dt) {
    actor.reactionLayer.step(dt, feel.damping);
    const bool contact = actor.awaitVisualGround ? actor.visualGround.has_value()
                                                 : actor.ragdoll.bodyOnGround;
    if (!contact || actor.landed) return;

    actor.landed = true;
    const float facing = actor.playerSide ? 1.f : -1.f;
    const auto hip = Ragdoll::project(actor.ragdoll.p[Ragdoll::Hip]);
    const Vec point = actor.visualGround.value_or(Vec{actor.pos.x + facing*(hip.x - 180.f)*.5f, actor.pos.y});
    effects.dust(point, actor.bodySpeed > 0 ? 1.f : -1.f, int(19*feel.particles));
    if (!actor.marks.empty()) {
        const auto chest = Ragdoll::project(actor.ragdoll.p[Ragdoll::Shoulder]);
        const Vec pool = actor.visualGround.value_or(Vec{actor.pos.x + facing*(chest.x - 180.f)*.5f, actor.pos.y});
        effects.groundBlood(pool + Vec{0,2}, facing);
    }
    feedback.shot(feel.impactShake*.47f);
    events.push_back(Event::BodyLand);
}

void Duel::updateFireState(float dt) {
    if (state == State::Waiting && inside) {
        state = State::Countdown;
        events.push_back(Event::Ready);
        events.push_back(Event::Tick);
    }
    if (state == State::Fighting) {
        elapsed += dt;
        if (pendingRealtimeTrigger && player.aiWeaponReady) {
            pendingRealtimeTrigger=false;
            click();
        }
        updateOpponent(dt, enemyProfile(round, difficulty));
        return;
    }
    if (state != State::Countdown) return;
    if (!inside) {
        state = State::Waiting;
        countdown = 3;
        return;
    }

    const int previousSecond = int(std::ceil(countdown));
    countdown -= dt;
    if (countdown <= 0) {
        state = State::Fighting;
        enemyTimer = enemyProfile(round, difficulty).drawDelay;
        events.push_back(Event::Fire);
    } else if (int(std::ceil(countdown)) != previousSecond) {
        events.push_back(Event::Tick);
    }
}

// 使用子彈上一幀到這一幀的線段查詢當前碰撞姿勢，避免跨過窄小的碰撞區。
void Duel::updateProjectiles(float dt) {
    for (auto& bullet : bullets) {
        bullet.prev = bullet.pos;
        bullet.pos = bullet.pos + bullet.vel*dt;
        bullet.life -= dt;
        Character& target = bullet.player ? enemy : player;
        Vec contact;
        const auto animatedHit=target.hitPose ? target.hitPose->trace(bullet.prev-target.pos,bullet.pos-target.pos)
                                             : std::optional<CharacterHitPose::Contact>{};
        const bool actorHit=target.hitPose ? bool(animatedHit) :
            intersects(bullet.prev,bullet.pos,target.pos+Vec{-34,-235},target.pos+Vec{34,0},&contact);
        if (animatedHit) contact=target.pos+animatedHit->point;
        if (bullet.life > 0 && target.alive() &&
            actorHit) {
            const float speed = length(bullet.vel);
            const Vec direction = speed > 0 ? bullet.vel*(1/speed) : Vec{bullet.player ? 1.f : -1.f, 0};
            impact(target,contact,direction,!bullet.player,animatedHit ? animatedHit->critical : contact.y<target.pos.y-190,
                   animatedHit ? std::optional<std::size_t>(animatedHit->segment) : std::nullopt);
            if (bullet.player) ++hits;
            bullet.life = 0;
        }
        if (bullet.life > 0 && !target.alive() && animatedHit) {
            const float speed=length(bullet.vel);
            const Vec direction=speed>0 ? bullet.vel*(1/speed) : Vec{bullet.player ? 1.f : -1.f,0};
            effects.groundedHit(contact,direction,target.pos.y);
            target.reactionLayer.hit(direction,target.pos.y-contact.y,false,true);
            if (target.livePose)
                target.liveImpact={ImpactGrade::Light,contact,direction,animatedHit->segment,target.liveImpact.sequence+1};
            if (target.physicalPose) target.physicalImpacts.push_back(target.liveImpact);
            if (target.ragdoll.active) {
                const float facing=target.playerSide ? 1.f : -1.f;
                target.ragdoll.push(target.ragdoll.p[Ragdoll::Shoulder],
                                    {direction.x*facing*32.f,direction.y*30.f,-10.f});
            }
            events.push_back(Event::Impact);
            bullet.life=0;
        }
        if (bullet.life > 0 && !target.alive() && target.ragdoll.active && !target.hitPose) {
            const float facing = target.playerSide ? 1.f : -1.f;
            const float speed = length(bullet.vel);
            const Vec direction = speed > 0 ? bullet.vel*(1.f/speed) : Vec{facing,0};
            const auto& body = target.ragdoll;
            for (int i = 0; i < Ragdoll::Count; ++i) {
                const auto node = body.p[i];
                const auto screen=Ragdoll::project(node);
                const Vec center = target.pos + Vec{facing*(screen.x-180.f)*.5f, (screen.y-471.f)*.5f};
                const float radius = (i==Ragdoll::Hip || i==Ragdoll::Shoulder) ? 22.f : 11.f;
                if (!intersects(bullet.prev, bullet.pos, center+Vec{-radius,-radius},
                                center+Vec{radius,radius}, &contact)) continue;
                target.ragdoll.push(node, {direction.x*facing*139.f, direction.y*139.f,-34.f});
                effects.groundedHit(contact,direction,target.pos.y);
                events.push_back(Event::Impact);
                bullet.life=0;
                break;
            }
        }
        if (bullet.life > 0 && bullet.prev.y < 550 && bullet.pos.y >= 550) {
            const float u=(550-bullet.prev.y)/(bullet.pos.y-bullet.prev.y);
            effects.dust(bullet.prev+(bullet.pos-bullet.prev)*u,bullet.vel.x>0 ? 1.f : -1.f,int(7*feel.particles));
            events.push_back(Event::GroundImpact);
            bullet.life=0;
        }
        if (bullet.pos.x < 0 || bullet.pos.x > 1280 || bullet.pos.y < 0 || bullet.pos.y > 720)
            bullet.life = 0;
    }
    bullets.erase(std::remove_if(bullets.begin(),bullets.end(),[](auto& b){return b.life<=0;}),bullets.end());
}

// 等待最後一發及判定延遲結束後結算，讓同時倒下仍可判為平手。
void Duel::updateSettlement(float dt) {
    const bool ammunitionSpent = player.gun.ammo == 0 && enemy.gun.ammo == 0 && bullets.empty();
    if (state == State::Fighting && (!player.alive() || !enemy.alive() || ammunitionSpent)) {
        state = State::Resolving;
        resolve = 1.1f;
    }
    if (state != State::Resolving) return;

    resolve -= dt;
    if (resolve > 0) return;
    if (player.finalTrigger.active() || enemy.finalTrigger.active() ||
        std::any_of(bullets.begin(),bullets.end(),[](const auto& b){return b.finalShot;})) return;
    if (player.livePose && enemy.livePose && !player.alive() && !enemy.alive()) {
        state=State::Draw;
        return;
    }
    if (!player.alive()) {
        state = State::Lose;
        events.push_back(Event::Lose);
    } else if (!enemy.alive()) {
        state = State::Win;
        result.accuracy = shots ? int(500.f*hits/shots) : 0;
        result.speed = int(std::max(0.f, 500.f - elapsed*50));
        result.health = int(player.hp*5);
        result.base = 500;
        score += result.total();
        events.push_back(Event::Win);
    } else {
        state = State::Draw;
    }
}
