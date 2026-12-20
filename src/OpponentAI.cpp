#include "Duel.h"
#include "Presentation.h"

void Duel::updateOpponent(float dt, const EnemyDifficultyProfile& profile) {
    if (!enemy.alive() || !player.alive() || enemy.gun.ammo==0) return;
    opponentRecovery=std::max(0.f,opponentRecovery-dt);
    enemyTimer=std::max(0.f,enemyTimer-dt);
    const bool countershot=profile.rhythm==EnemyRhythm::Countershot;
    // The station guard answers a shot as soon as the revolver is ready.
    const bool reply=countershot && enemy.gun.ammo>player.gun.ammo;
    const int fired=6-enemy.gun.ammo;
    const bool offBeat=fired%2!=0;
    const float phase=float((round*7+fired*3)%10)*.10f;
    const bool aimHigh=!countershot && phase<profile.highAim &&
        (profile.rhythm!=EnemyRhythm::Alternating || offBeat);
    const auto center=[&](int segment,float height) {
        if (!player.hitPose) return player.pos+Vec{0,-height};
        const auto& joint=player.hitPose->segments[segment];
        return player.pos+(joint.a+joint.b)*.5f;
    };
    const Vec torso=center(1,134), head=center(0,211);
    const Vec observed=aimHigh ? head : torso;
    if (!opponentTracking) {
        opponentTarget=observed;
        previousObservation=observed;
        opponentTracking=true;
    }
    const Vec movement=observed-previousObservation;
    previousObservation=observed;
    // 只外推已看見的姿勢變化。中後段對手才會預判水平移動。
    const float lead=round>=6 && dt>0 ? std::clamp(movement.x*.075f/dt,-9.f,9.f) : 0;
    const Vec desired=observed+Vec{lead,0};
    opponentTarget=opponentTarget+(desired-opponentTarget)*(1-std::exp(-dt*profile.tracking));
    if (enemy.recoil==0) enemy.aim=opponentTarget;
    if ((!reply && enemyTimer>0) || opponentRecovery>0 || enemy.gun.cooldown>0 || !enemy.aiWeaponReady) return;
    const Vec error{random(-.68f,.68f)*profile.spread,random(-1,1)*profile.spread};
    shoot(enemy,(countershot ? torso : opponentTarget)+error,false,countershot);
    float rhythm=1;
    if (profile.rhythm==EnemyRhythm::Pair) rhythm=offBeat ? 1.28f : .73f;
    else if (profile.rhythm==EnemyRhythm::Alternating) rhythm=offBeat ? .82f : 1.13f;
    const float pressure=round>=5 && player.gun.cooldown>.05f ? .84f : 1.f;
    enemyTimer=profile.interval*rhythm*pressure+random(-.033f,.033f);
}
