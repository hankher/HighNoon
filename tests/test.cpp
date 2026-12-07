#include "WindowLayout.h"
#include "Duel.h"
#include "Bonus.h"
#include "PoseMesh.h"
#include "Presentation.h"
#include "RagdollSkin.h"
#include "FinalWheel.h"
#include "TrailFinale.h"
#include "CharacterAnimation.h"
#include "PoseWarp.h"
#include <sstream>
#include <cassert>
#include <cstdlib>
#include <iostream>
static void testSettlement() {
    constexpr float step = 1.f / 60.f;
    Duel duel;
    duel.score = 250;
    duel.reset();
    duel.move({85, 635});
    for (int i = 0; i < 185; ++i) duel.update(step);
    assert(duel.state == State::Fighting);
    duel.enemyTimer = 100;
    duel.move({990, 335});
    for (int shot = 0; shot < 2; ++shot) {
        duel.click();
        for (int frame = 0; frame < 22; ++frame) duel.update(step);
    }
    for (int frame = 0; frame < 80; ++frame) duel.update(step);
    assert(duel.state == State::Win);
    assert(duel.result.accuracy == 500 && duel.result.health == 500 && duel.result.base == 500);
    assert(duel.result.speed == int(std::max(0.f, 500.f - duel.elapsed * 50)));
    const int total = 250 + duel.result.total();
    assert(duel.score == total);
    for (int frame = 0; frame < 80; ++frame) duel.update(step);
    assert(duel.score == total);
    duel.reset(2);
    assert(duel.score == total && duel.result.total() == 0);

    Bonus bonus;
    bonus.reset(2);
    bonus.move({85, 635});
    for (int frame = 0; frame < 190; ++frame) bonus.update(step);
    assert(bonus.click(bonus.targets.front().pos));
    for (int frame = 0; frame < 45; ++frame) bonus.update(step);
    assert(bonus.score == 100);
    assert(bonus.click({978, 390}));
    for (int frame = 0; frame < 45; ++frame) bonus.update(step);
    assert(bonus.finished && bonus.failed && bonus.score == 0);
}

static void testCombatPresentation() {
    Duel duel;
    duel.reset();
    duel.state = State::Fighting;
    duel.enemyTimer = 100;
    duel.feedback.shot(6);
    duel.feedback.advance(.012f,duel.feel);
    duel.move({990, 440});
    const Vec target = duel.aimPoint();
    duel.click();
    const auto& bullet = duel.bullets.front();
    assert(length(bullet.pos - visualTip(duel.player, true, target, 1)) < .001f);
    const Vec offset = target - bullet.pos;
    assert(length(offset - bullet.vel*(length(offset)/length(bullet.vel))) < .002f);
    assert(length(duel.player.muzzleEffects.front().origin - bullet.pos) < .001f);
    Character restricted;
    restricted.pos = duel.player.pos;
    const auto backClick = launchProjectile(restricted, true, {10, 440});
    assert(backClick.vel.x > 0);
    for (int i = 0; i < 90; ++i) duel.update(1.f/60.f);
    assert(duel.hits == 1 && duel.enemy.marks.size() == 1);
    assert(!duel.effects.stains().empty());
    assert(duel.player.muzzleEffects.empty());
    duel.reset();
    assert(duel.effects.stains().empty() && duel.enemy.marks.empty());

    Ragdoll ragdoll;
    ragdoll.start();
    const Vec hand{Ragdoll::rest[Ragdoll::HandL].x, Ragdoll::rest[Ragdoll::HandL].y};
    assert(length(RagdollSkin(ragdoll).deform(hand) - hand) < .001f);
    ragdoll.p[Ragdoll::HandL].x += 20;
    assert(RagdollSkin(ragdoll).deform(hand).x > hand.x + 5.f);
}

static void testImpactAndFollowUp() {
    constexpr float step=1.f/60;
    Duel duel;
    duel.reset();
    duel.state=State::Fighting;
    duel.enemyTimer=100;
    const float enemyStart=duel.enemy.pos.x, playerStart=duel.player.pos.x;
    duel.bullets.push_back({{enemyStart-55,440},{enemyStart-55,440},{2700,0},true});
    duel.bullets.push_back({{playerStart+55,440},{playerStart+55,440},{-2700,0},false});
    duel.update(step);
    assert(duel.feedback.freeze>0);
    assert(duel.enemy.bodySpeed>0 && duel.player.bodySpeed<0);
    assert(duel.enemy.hp==66 && duel.player.hp==66);
    for(int i=0;i<14;++i) duel.update(step);
    assert(duel.enemy.pos.x>enemyStart+9 && duel.player.pos.x<playerStart-9);
    assert(duel.enemy.tilt>.08f && duel.player.tilt<-.08f);
    const float enemyX=duel.enemy.pos.x;
    duel.bullets.push_back({{enemyX-55,330},{enemyX-55,330},{2700,0},true});
    duel.update(step);
    assert(duel.state==State::Resolving && !duel.enemy.alive());
    const int hits=duel.hits, scoredShots=duel.shots;
    duel.move({900,230});
    duel.click();
    assert(duel.player.gun.ammo==5 && duel.shots==scoredShots);
    for (int i=0;i<120;++i) duel.update(step);
    assert(duel.state==State::Win && duel.enemy.ragdoll.active && duel.enemy.landed);
    assert(duel.enemy.pos.x - (duel.enemy.ragdoll.p[Ragdoll::Hip].x-180)*.5f > enemyStart+20.f);
    const int score=duel.score;
    duel.click();
    assert(duel.player.gun.ammo==4 && duel.hits==hits && duel.shots==scoredShots);
    for (int i=0;i<65;++i) duel.update(step);
    assert(duel.score==score);

    Bonus bonus;
    bonus.reset(1);
    bonus.move({85,635});
    for (int i=0;i<185;++i) bonus.update(step);
    assert(bonus.click(bonus.targets.front().pos));
    for (int i=0;i<24;++i) bonus.update(step);
    assert(!bonus.targets.front().active && bonus.hits==1 && bonus.score==100);
    assert(bonus.debris.size()>10 && bonus.debris.front().material==DebrisMaterial::Glass);
    assert(std::find(bonus.events.begin(),bonus.events.end(),Event::Glass)!=bonus.events.end());
    for (int i=0;i<60;++i) bonus.update(step);
    assert(bonus.debris.empty());
}

static void testLayeredHitReaction() {
    GameFeelConfig config;
    std::istringstream custom("hit_stop 0.052\nparticles 0.5\n");
    assert(config.load(custom) && config.hitStop==.052f);
    std::istringstream invalid("hit_stop 9\n");
    assert(!config.load(invalid) && config.hitStop==.052f);

    HitReactionController layers;
    layers.hit({1,0},210,true,false);
    layers.step(.08f,config.damping);
    const Vec head{0,-213}, foot{0,0};
    const Vec first=layers.offset(head,false);
    assert(first.x>3 && length(layers.offset(foot,false))==0);
    layers.hit({1,0},146,false,false);
    assert(length(layers.offset(head,false)-first)<.001f);
    assert(layers.revision==2);
    layers.step(.07f,config.damping);
    assert(layers.offset({0,-130},false).x>4);
    layers.step(1.8f,config.damping);
    assert(!layers.active());

    ImpactFeedbackSystem feedback;
    feedback.impact({5,7},false,config);
    assert(feedback.advance(.03f,config)==0 && feedback.freeze>0);
    assert(feedback.advance(.03f,config)>0 && feedback.freeze==0);
    feedback.impact({5,7},true,config);
    feedback.advance(.08f,config);
    assert(feedback.scale==config.slowScale);
    for (int i=0;i<60;++i) feedback.advance(1.f/60,config);
    assert(feedback.scale==1 && length(feedback.offset())<.01f);

    animation::Library clips;
    animation::Animator animator;
    animator.reset(clips);
    animation::Signals signals;
    signals.armed=true;
    signals.preserveHit=true;
    signals.wounds=1;
    animator.step(clips,signals,.01f);
    animator.step(clips,signals,.09f);
    signals.wounds++;
    animator.step(clips,signals,.01f);
    assert(animator.state()==animation::State::Hit && animator.elapsed()>.09f);
    signals.fired++;
    animator.step(clips,signals,.01f);
    assert(animator.state()==animation::State::Recoil);
    signals.wounds++;
    animator.step(clips,signals,.01f);
    assert(animator.state()==animation::State::Hit && animator.elapsed()>.09f);
    signals.falling=true;
    animator.step(clips,signals,.01f);
    animator.step(clips,signals,.12f);
    signals.wounds++;
    animator.step(clips,signals,.01f);
    assert(animator.state()==animation::State::Fall && animator.elapsed()>.12f);
}

static void testFinalWheelAndSpatialImpact() {
    using Phase=FinalWheel::Phase;
    FinalWheel wheel;
    assert(!wheel.start(-1) && !wheel.start(6));
    wheel.change(-4);
    assert(wheel.loaded()==1);
    wheel.change(9);
    assert(wheel.loaded()==5 && wheel.insertion(4)==0);
    wheel.update(.36f);
    assert(wheel.insertion(4)==1);
    for (int slot=0;slot<FinalWheel::slots;++slot) {
        wheel.reset();
        wheel.change(2);
        assert(wheel.successChance()==.5f && wheel.start(slot));
        assert(!wheel.start(slot));
        wheel.change(2);
        assert(wheel.loaded()==3);
        const auto stopped=wheel.update(2.86f);
        assert(stopped.locked && wheel.phase()==Phase::Suspense);
        const float stopAngle=wheel.angle()+slot*FinalWheel::slotStep;
        assert(std::abs(stopAngle-4*FinalWheel::fullTurn)<.001f);
        const auto roll=wheel.update(.85f);
        if (slot<3) {
            assert(roll.fired && !roll.won && wheel.phase()==Phase::Firing);
            assert(wheel.update(.15f).shattered && wheel.phase()==Phase::Breaking);
            assert(wheel.update(1.25f).lost && wheel.phase()==Phase::Lost);
        } else {
            assert(roll.won && !roll.fired && wheel.phase()==Phase::Won);
        }
        const auto idle=wheel.update(3.f);
        assert(!idle.won && !idle.lost && !idle.fired && !idle.shattered);
    }

    // The tie-break starts empty and waits for its last insertion before spinning.
    wheel.reset(true);
    assert(wheel.isTieBreak() && wheel.loaded()==0 && !wheel.start(0));
    wheel.change(1);
    assert(!wheel.canSpin());
    wheel.change(-1);
    assert(!wheel.start(0));
    wheel.change(1);
    wheel.update(.36f);
    assert(wheel.canSpin() && wheel.start(5));
    assert(!wheel.pull());
    assert(wheel.update(4.f).locked && wheel.phase()==Phase::PlayerTurn);
    assert(wheel.playerTurn() && wheel.turnNumber()==1 && wheel.selected()==5);
    assert(!wheel.update(4.f).fired && wheel.phase()==Phase::PlayerTurn);
    assert(wheel.pull() && !wheel.pull());
    const auto blank=wheel.update(.84f);
    assert(blank.empty && !blank.won && !blank.lost && wheel.phase()==Phase::Empty);
    wheel.update(.65f);
    assert(!wheel.playerTurn() && wheel.turnNumber()==2 && wheel.selected()==0);
    const auto opponent=wheel.update(1.f);
    assert(opponent.fired && opponent.won && wheel.phase()==Phase::Won);

    wheel.reset(true);
    wheel.change(1);
    wheel.update(.36f);
    assert(wheel.start(4));
    wheel.update(3.f);
    assert(wheel.pull());
    const auto swapBack=wheel.update(3.f);
    assert(swapBack.empty && !swapBack.won && !swapBack.lost);
    assert(wheel.phase()==Phase::PlayerTurn && wheel.playerTurn() && wheel.turnNumber()==3);
    assert(wheel.selected()==0 && wheel.pull());
    const auto player=wheel.update(3.f);
    assert(player.fired && player.lost && !player.won && wheel.phase()==Phase::Lost);
    wheel.reset();
    assert(!wheel.isTieBreak() && wheel.loaded()==1 && wheel.canSpin());

    Ragdoll rig;
    rig.startFromImpact(.3f,120.f,1.f,0,.6f);
    assert(std::abs(rig.p[Ragdoll::HandR].z-Ragdoll::rest[Ragdoll::HandR].z)>12);
    const auto volume=RagdollSkin(rig).sample({155,200});
    assert(std::isfinite(volume.z) && std::abs(volume.z)>1);
    const auto near=Ragdoll::project({250,280,55});
    const auto far=Ragdoll::project({250,280,-55});
    assert(near.x>250 && far.x<250 && near.y<280 && far.y>280);
    for (int i=0;i<120;++i) rig.step(1.f/60);
    for (auto p:rig.p) assert(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z));
}

static void testAnimationPipeline() {
    testLayeredHitReaction();
    CharacterHitPose collision;
    collision.segments[0]={{0,-26},{0,-20},4,true};
    collision.segments[1]={{0,-12},{6,0},6,false};
    const auto head=collision.trace({-40,-23},{40,-23});
    assert(head && head->critical && head->point.x<0);
    const auto torso=collision.trace({-40,-6},{40,-6});
    assert(torso && !torso->critical);
    CharacterHitPose neckGap;
    neckGap.segments[0]={{0,-36},{0,-28},4,true};
    neckGap.segments[1]={{0,-12},{0,0},4};
    assert(!neckGap.trace({-40,-20},{40,-20}));
    neckGap.segments[CharacterHitPose::Neck]={{0,-12},{0,-28},3};
    for (const auto direction : {1.f,-1.f}) {
        const auto neck=neckGap.trace({-40*direction,-20},{40*direction,-20});
        assert(neck && neck->segment==CharacterHitPose::Neck && !neck->critical);
        const auto mark=neckGap.attach(neck->segment,neck->point);
        assert(neckGap.place(mark));
    }
    assert(!collision.trace({-40,-34},{40,-34}));
    collision.segments[0]={{34,-4},{34,-4},4,true};
    assert(!collision.trace({-40,-23},{40,-23}));

    using AnimationState=animation::State;
    animation::Library library;
    std::string error;
    std::istringstream valid(
        "animation 1\n"
        "rig -25 -70 -35 -42 -32 -20\n"
        "clip ready 1 loop\n"
        "key 0 0 0 0 0\n"
        "key 0.5 0 0 4 0\n"
        "key 1 0 0 0 0\n"
        "sheet full \"assets/animation/rendered atlas.png\" 8 4 24 42 2 4 4 12 39 1.5\n"
        "end\n"
        "clip aim 1 loop\n"
        "sheet body assets/animation/aim.png 0 0 24 42 1 1 1 12 39 1\n"
        "end\n"
        "part forearm assets/animation/arm.png 7 0 24 42\n");
    assert(library.load(valid,error) && error.empty());
    const auto& ready=library.at(AnimationState::Ready);
    assert(ready.pose(.25f).lift==2 && ready.pose(1.25f).lift==2);
    assert(ready.sheet->frame(.26f,true).x==32);
    assert(ready.sheet->frame(.51f,true).y==46);
    assert(ready.sheet->frame(1.01f,true).x==8);
    assert(ready.sheet->frame(3,false).x==32 && ready.sheet->frame(3,false).y==46);
    assert(ready.sheet->fits(56,88) && !ready.sheet->fits(55,88));
    assert(library.part(animation::Layer::Forearm)->source.x==7);
    Character actorWithRig;
    actorWithRig.pos={285,550};
    const Vec aim{922,401};
    const Vec original=visualTip(actorWithRig,true,aim,1);
    actorWithRig.aimRig=library.rig();
    assert(actorWithRig.aimRig && actorWithRig.aimRig->shoulder.y==-70);
    const auto shot=launchProjectile(actorWithRig,true,aim);
    assert(length(shot.pos-original)>1 && length(shot.pos-visualTip(actorWithRig,true,aim,1))<.001f);
    assert(library.at(AnimationState::Aim).pose(.25f).extension==1);

    std::istringstream wrongSocket(
        "animation 1\nclip aim 1 once\nsheet full assets/baked.png 0 0 24 42 1 1 2 12 42 1\nend\n");
    assert(!library.load(wrongSocket,error) && error.find("directional muzzle")!=std::string::npos);
    assert(library.at(AnimationState::Aim).sheet->composition==animation::Composition::BodyOnly);
    std::istringstream escaped("animation 1\npart body assets/../outside.png 0 0 24 42\n");
    assert(!library.load(escaped,error));
    std::istringstream disordered(
        "animation 1\nclip fall 1 once\nkey 0.8 0 0 0 1\nkey 0.2 0 0 0 1\nend\n");
    assert(!library.load(disordered,error));

    animation::Animator actor;
    actor.reset(library);
    animation::Signals signals;
    actor.step(library,signals,.25f);
    assert(actor.state()==AnimationState::Ready && actor.pose().lift==2);
    signals.armed=true;
    actor.step(library,signals,.016f);
    assert(actor.state()==AnimationState::Draw && actor.pose().lift==2);
    actor.step(library,signals,.04f);
    assert(actor.pose().extension>0 && actor.pose().extension<.42f && actor.pose().lift>0);
    actor.step(library,signals,.30f);
    assert(actor.state()==AnimationState::Aim);
    ++signals.fired;
    signals.recoil=1;
    actor.step(library,signals,0);
    assert(actor.state()==AnimationState::Recoil && actor.pose().extension==1 && actor.pose().kick==1);
    ++signals.wounds;
    actor.step(library,signals,.016f);
    assert(actor.state()==AnimationState::Hit);
    actor.step(library,signals,.1f);
    ++signals.wounds;
    actor.step(library,signals,.016f);
    assert(actor.state()==AnimationState::Hit && actor.elapsed()==0);
    signals.falling=true;
    actor.step(library,signals,.016f);
    assert(actor.state()==AnimationState::Fall);
    actor.step(library,signals,.27f);
    assert(actor.pose().collapse==1);
    signals.grounded=true;
    actor.step(library,signals,.50f);
    assert(actor.state()==AnimationState::Grounded && actor.pose().collapse==1);
    actor.reset(library);
    assert(actor.state()==AnimationState::Ready && actor.elapsed()==0);

    std::istringstream baked(
        "animation 1\nclip aim 1 loop\n"
        "sheet full assets/baked.png 0 0 24 42 3 3 1 12 42 2\n"
        "angles 3 1 -30 30\nmuzzle 0 20 9\nmuzzle 1 21 14\nmuzzle 2 20 19\nend\n");
    assert(library.load(baked,error));
    const auto& bakedSheet=*library.at(AnimationState::Aim).sheet;
    actorWithRig.bakedAim=bakedSheet.shotGrid();
    actorWithRig.appearance=1;
    assert(actorWithRig.bakedAim);
    for (bool own : {true,false}) {
        const Vec right=actorWithRig.pos+Vec{own ? 400.f : -400.f,-260};
        const auto& grid=*actorWithRig.bakedAim;
        const int view=grid.view(actorWithRig.pos,right,!own);
        assert(view==2 && bakedSheet.frame(0,true,view).x==48);
        const auto projectile=launchProjectile(actorWithRig,own,right);
        assert(length(projectile.pos-grid.origin(actorWithRig.pos,view,!own))<.001f);
        assert(length(projectile.pos-visualTip(actorWithRig,own,right,1))<.001f);
        const Vec ray=right-projectile.pos;
        assert(length(projectile.vel*(1.f/length(projectile.vel))-ray*(1.f/length(ray)))<.001f);
    }
    actorWithRig.bakedAim->continuous=true;
    const Vec first=actorWithRig.pos+Vec{440,-54};
    const Vec adjacent=first+Vec{0,1};
    const Vec muzzleA=visualTip(actorWithRig,true,first,1);
    const Vec muzzleB=visualTip(actorWithRig,true,adjacent,1);
    assert(length(muzzleB-muzzleA)>.001f && length(muzzleB-muzzleA)<.30f);
    assert(length(launchProjectile(actorWithRig,true,adjacent).pos-muzzleB)<.001f);
    PoseWarp warp;
    warp.active=true;
    warp.source={Vec{10,20},Vec{27,26},Vec{46,27}};
    warp.delta={Vec{},Vec{1,2},Vec{2,4}};
    assert(length(warp.map(warp.source[2])-Vec{48,31})<.001f);
    assert(length(warp.map({130,200})-Vec{130,200})<.001f);
}

static void testDifficultyAndDamageAttachment() {
    constexpr float tick=1.f/120;
    const bool report=std::getenv("HIGHNOON_QA_AI_TABLE")!=nullptr;
    if (report) std::cout<<"round,normal_seconds,hard_seconds,expert_seconds\n";
    for (int round=1;round<=9;++round) {
        float first[3]{};
        for (int mode=0;mode<3;++mode) {
            Duel game;
            game.difficulty=static_cast<EnemyDifficulty>(mode);
            game.reset(round);
            game.move({85,635});
            for (int i=0;i<400 && game.state!=State::Fighting;++i) {
                game.update(tick);
                assert(game.enemy.gun.ammo==6);
            }
            assert(game.state==State::Fighting);
            while (game.elapsed<2 && game.enemy.gun.ammo==6) game.update(tick);
            assert(game.enemy.gun.ammo==5);
            first[mode]=game.elapsed;
        }
        assert(first[0]>first[1] && first[1]>first[2]);
        if (report) std::cout<<round<<','<<first[0]<<','<<first[1]<<','<<first[2]<<'\n';
    }
    Duel holstered;
    holstered.reset(9);
    holstered.state=State::Fighting;
    holstered.enemy.aiWeaponReady=false;
    for (int i=0;i<150;++i) holstered.update(tick);
    assert(holstered.enemy.gun.ammo==6 && holstered.bullets.empty());

    assert(enemyProfile(1,EnemyDifficulty::Hard).spread>4*enemyProfile(9,EnemyDifficulty::Hard).spread);

    CharacterHitPose pose;
    pose.segments[4]={{-20,-20},{20,-20},6};
    const auto contact=pose.trace({0,0},{0,-24});
    assert(contact && contact->segment==4);
    const auto attachment=pose.attach(contact->segment,{10,-17});
    assert(attachment.along==.75f);
    pose.segments[4]={{30,0},{30,40},6};
    const auto point=pose.place(attachment);
    assert(point && length(*point-Vec{27,30})<.001f);
    pose.segments[4].radius=0;
    assert(!pose.place(attachment));
    CharacterDamageState damage;
    damage.noteHit(false,4,false);
    assert(damage.severity==CharacterDamageState::Severity::Light && damage.trauma[4]==1);
    damage.noteHit(false,4,false);
    assert(damage.severity==CharacterDamageState::Severity::Heavy && damage.trauma[4]==2);
    damage.noteHit(true,0,true);
    assert(damage.severity==CharacterDamageState::Severity::Down);
}

static void testDuelCountdownAndReset() {
    Duel duel;
    duel.reset();
    duel.click();
    assert(duel.player.gun.ammo == 6);

    duel.move({85,635});
    duel.update(1);
    assert(duel.state == State::Countdown);
    duel.move({300,300});
    duel.update(.1f);
    assert(duel.state == State::Waiting && duel.countdown == 3);
    assert(std::count(duel.events.begin(), duel.events.end(), Event::Ready) == 1);
    assert(std::count(duel.events.begin(), duel.events.end(), Event::ReadyCancelled) == 1);

    duel.move({85,635});
    for (int i = 0; i < 190; ++i) duel.update(1.f/60);
    assert(duel.state == State::Fighting);
    assert(std::count(duel.events.begin(), duel.events.end(), Event::Ready) == 2);
    duel.move({990,420});
    duel.click();
    assert(duel.player.gun.ammo == 5);
    assert(!duel.bullets.empty());
    const Vec muzzle = visualTip(duel.player, true, duel.mouse, 1.f);
    assert(length(duel.bullets.back().pos - muzzle) < .001f);
    for (int i = 0; i < 18; ++i) duel.update(1.f/60);
    assert(duel.enemy.hp == 66 && duel.hits == 1);

    duel.reset(3);
    assert(duel.round == 3 && duel.player.gun.ammo == 6 && duel.bullets.empty());
}

static void testBonusStages() {
    Bonus bonus;
    for (int stage = 1; stage <= 4; ++stage) {
        bonus.reset(stage);
        assert(bonus.targets.size() == (stage == 3 ? 1u : 6u));
        assert(!bonus.click(bonus.targets[0].pos));
        bonus.move({85,635});
        bonus.update(.3f);
        bonus.move({85,635});
        assert(std::count(bonus.events.begin(), bonus.events.end(), Event::Ready) == 1);
        bonus.move({400,250});
        assert(bonus.countdown == 3 && bonus.events.back() == Event::ReadyCancelled);
        bonus.move({85,635});
        for (int i = 0; i < 190; ++i) bonus.update(1.f/60);
        assert(bonus.started);
        assert(bonus.click(bonus.targets[0].pos));
        assert(bonus.player.gun.ammo == 5);
        for (int i = 0; i < 30; ++i) bonus.update(1.f/60);
        if (stage < 4) assert(bonus.hits == 1);
    }

    bonus.reset(2);
    bonus.move({85,635});
    for (int i = 0; i < 190; ++i) bonus.update(1.f/60);
    for (int target = 0; target < 6; ++target) {
        assert(bonus.click(bonus.targets[target].pos));
        for (int i = 0; i < 45; ++i) bonus.update(1.f/60);
        assert(!bonus.failed && bonus.hits == target + 1);
    }
    assert(bonus.finished && bonus.score == 600);
}

static void testFallbackPoseGeometry() {
    Ragdoll ragdoll;
    ragdoll.start();
    for (int i = 0; i < 360; ++i) ragdoll.step(1.f/60);
    for (auto point : ragdoll.p) {
        assert(std::isfinite(point.x) && std::isfinite(point.y));
        assert(point.y <= 465.01f);
    }
    for (auto link : ragdoll.links)
        assert(std::abs(Ragdoll::norm(ragdoll.p[link.a] - ragdoll.p[link.b]) - link.length) < 18.f);

    for (int x = 0; x <= 24; ++x) {
        for (int y = 0; y <= 32; ++y) {
            const auto point = poseVertex(x/24.f, y/32.f, 1, 1, 1, 1);
            assert(std::isfinite(point.x) && std::isfinite(point.y));
        }
    }
    const auto foot = poseVertex(.5f, 1, 1, 0, 0, 0);
    assert(std::abs(foot.y - 1) < .001f);
}

static void testFallbackCriticalHit() {
    Duel duel;
    duel.reset();
    duel.state = State::Fighting;
    duel.enemyTimer = 100;
    duel.bullets.push_back({{900,330}, {900,330}, {2700,0}, true});
    duel.update(.04f);
    assert(duel.enemy.hp == 32);
}

static void testDirectionalImpactCamera() {
    GameFeelConfig config;
    ImpactFeedbackSystem feedback;
    feedback.useDirectionalJolt();
    feedback.impact({1000,450},true,config,1.5f);
    assert(length(feedback.offset())<.001f);
    unsigned crossings=0;
    int prior=0;
    float strongest=0;
    for (int tick=0;tick<48;++tick) {
        feedback.advance(1.f/240,config);
        const float x=feedback.offset().x;
        const int sign=x>.001f ? 1 : x<-.001f ? -1 : 0;
        strongest=std::max(strongest,x);
        if (sign && prior && sign!=prior) ++crossings;
        if (sign) prior=sign;
    }
    assert(strongest>3.f && crossings<=1 && length(feedback.offset())<.001f);
}

static void testFinalTrigger() {
    assert(LiveImpact::gradeHit(false,false,66,1)==ImpactGrade::Light);
    assert(LiveImpact::gradeHit(false,false,32,1)==ImpactGrade::Heavy);
    assert(LiveImpact::gradeHit(false,true,0,1)==ImpactGrade::Lethal);
    assert(LiveImpact::gradeHit(true,true,0,0)==ImpactGrade::HeadshotKill);
    FinalTrigger lost;
    lost.begin(1.f,.20f,true);
    lost.advance(.12f,false,false);
    assert(!lost.active() && !lost.due());

    Duel duel;
    duel.reset();
    duel.state=State::Fighting;
    duel.enemyTimer=100;
    duel.setFinalTriggerDiagnostic(FinalTriggerPhase::Ground);
    auto& enemy=duel.enemy;
    enemy.livePose=enemy.liveGunHeld=true;
    enemy.liveMuzzle=enemy.pos+Vec{-33,-55};
    enemy.liveBarrel={-.8f,-.6f};
    enemy.hp=30;
    enemy.hitPose.emplace();
    enemy.hitPose->segments[1]={{0,-90},{0,-170},28,false};
    duel.bullets.push_back({enemy.pos+Vec{-35,-125},{},Vec{2700,0},true});
    duel.update(1.f/60);
    assert(!enemy.alive() && duel.state==State::Resolving);
    for (int frame=0;frame<55;++frame) duel.update(1.f/60);
    assert(enemy.gun.ammo==6 && enemy.finalTrigger.active() && !enemy.finalTrigger.due());
    enemy.liveMuzzle.reset();
    enemy.visualGround=enemy.pos;
    duel.update(1.f/60);
    assert(enemy.gun.ammo==6 && enemy.finalTrigger.due());

    enemy.liveMuzzle=enemy.pos+Vec{-33,-55};
    duel.update(1.f/60);
    assert(enemy.gun.ammo==5 && enemy.firedLast==FinalTriggerPhase::Ground && !enemy.finalTrigger.active());
    assert(duel.bullets.size()==1 && duel.bullets[0].finalShot);
    assert(length(duel.bullets[0].vel-enemy.liveBarrel*2700)<.001f);
    for (int frame=0;frame<120;++frame) duel.update(1.f/60);
    assert(enemy.gun.ammo==5 && duel.state==State::Win);
}

static void testRealtimeDrawAndMuzzle() {
    Duel duel;
    duel.reset();
    duel.player.livePose=true;
    duel.player.aiWeaponReady=false;
    duel.player.liveMuzzle=Vec{319,411};
    duel.move({990,411});
    duel.click();
    assert(duel.player.gun.ammo==6);

    duel.state=State::Fighting;
    duel.enemyTimer=100;
    duel.click();
    duel.click();
    duel.update(1.f/60);
    assert(duel.bullets.empty() && duel.player.gun.ammo==6);

    duel.player.aiWeaponReady=true;
    duel.update(1.f/60);
    assert(duel.bullets.size()==1 && duel.player.gun.ammo==5);
    assert(duel.player.muzzleEffects.size()==1);
    assert(length(duel.player.muzzleEffects[0].origin-*duel.player.liveMuzzle)<.001f);
    duel.update(1.f/60);
    assert(duel.player.gun.ammo==5);
}

static void testPhysicalDuelRules() {
    Duel duel;
    duel.reset();
    duel.state=State::Fighting;
    duel.enemyTimer=100;
    auto& actor=duel.player;
    actor.livePose=actor.physicalPose=true;
    duel.move({950,450});
    duel.click();
    assert(actor.gun.ammo==6 && duel.bullets.empty());
    actor.liveMuzzle=Vec{319,411};
    actor.liveBarrel={.8f,.6f};
    duel.click();
    assert(actor.gun.ammo==5 && duel.bullets.size()==1);
    assert(length(duel.bullets[0].vel-actor.liveBarrel*2700)<.001f);
    const auto starting=actor.pos;
    actor.bodySpeed=108;
    actor.update(.10f);
    assert(length(actor.pos-starting)==0);
    actor.hp=0;
    actor.update(.2f);
    assert(!actor.ragdoll.active);
    duel.state=State::Lose;
    duel.click();
    assert(actor.gun.ammo==5);

    duel.reset();
    duel.state=State::Fighting;
    auto& opponent=duel.enemy;
    opponent.physicalPose=opponent.livePose=true;
    opponent.hitPose.emplace();
    opponent.hitPose->segments[1]={{0,-90},{0,-170},28,false};
    duel.bullets.push_back({opponent.pos+Vec{-35,-125},{},Vec{2700,0},true});
    duel.update(1.f/60);
    assert(opponent.physicalImpacts.size()==1 && opponent.physicalImpacts[0].segment==1);
    assert(opponent.hp==66);

    duel.reset();
    duel.state=State::Fighting;
    opponent.physicalPose=opponent.livePose=true;
    auto& segments=opponent.hitPose.emplace().segments;
    segments[0]={{-52,-13},{-62,-12},5,true};
    segments[1]={{-28,-10},{0,0},8,false};
    segments[CharacterHitPose::Neck]={{-28,-10},{-52,-13},4};
    const auto start=opponent.pos+Vec{-42,-32};
    duel.bullets.push_back({start,{},Vec{0,2700},true});
    duel.update(1.f/60);
    assert(duel.bullets.empty() && duel.hits==1 && opponent.hp==66);
    assert(opponent.physicalImpacts.size()==1 && opponent.physicalImpacts[0].segment==CharacterHitPose::Neck);
}

static void testTrailFinale() {
    using Phase=TrailFinale::Phase;
    TrailFinale finale;
    assert(!finale.active() && !finale.shoot(TrailFinale::bellPosition));
    finale.start(1200);
    assert(finale.state()==Phase::Approach && !finale.shoot(TrailFinale::bellPosition));
    assert(!finale.update(2.f).bell && finale.state()==Phase::Aim);
    const Vec throughBell=TrailFinale::bellPosition-TrailFinale::aimShoulder;
    const Vec pastBell=TrailFinale::bellPosition+throughBell*.28f;
    assert(finale.shoot(pastBell));
    assert(finale.shotEnd().x<TrailFinale::bellPosition.x);
    assert(finale.shotOrigin().x<finale.shotEnd().x);
    assert(finale.hitBell() && !finale.shoot({100,100}));
    const float impactTime=finale.travelTime();
    assert(!finale.update(impactTime-.01f).bell);
    assert(finale.update(.02f).bell && !finale.update(.2f).bell);
    assert(!finale.update(1.23f).result && finale.state()==Phase::HorseApproach);
    assert(!finale.update(2.3f).result && finale.state()==Phase::Mount);
    assert(!finale.update(1.35f).result && finale.state()==Phase::Ride);
    assert(finale.update(3.2f).result && !finale.update(1.f).result);
    assert(finale.state()==Phase::Result && finale.totalScore()==1700);
    finale.close();
    assert(!finale.active());
    finale.start(1200);
    finale.update(2.f);
    assert(finale.shoot({720,330}));
    const auto miss=finale.update(12.f);
    assert(miss.result && !miss.bell && !finale.hitBell() && finale.totalScore()==1200);
    finale.start(1200);
    finale.update(2.f);
    assert(finale.shoot(TrailFinale::aimShoulder+throughBell*.5f));
    assert(finale.hitBell());
    finale.start(1200);
    finale.update(2.f);
    assert(finale.shoot({100,400}));
    assert(!finale.hitBell());
}

static void testWindowLayout() {
    const auto normal=WindowLayout::fit(1600,900);
    assert(normal.x==0 && normal.y==0 && normal.w==1600 && normal.h==900);
    const auto wide=WindowLayout::fit(2560,1080);
    assert(wide.x==320 && wide.y==0 && wide.w==1920);
    assert(!wide.aim(wide.x-1,400) && !wide.aim(wide.x+wide.w,400));
    const auto portrait=WindowLayout::fit(1000,1200);
    assert(portrait.y>0 && !portrait.aim(500,portrait.y-1));
    const auto retina=WindowLayout::fit(2880,1800);
    const auto center=retina.aim(1440,900);
    assert(center && center->x==640 && center->y==360);
    const auto left=retina.aim(retina.x,retina.y);
    assert(left && left->x==0 && left->y==0);
    assert(!WindowLayout::fit(0,0).aim(0,0));
}

int main() {
    testWindowLayout();
    testPhysicalDuelRules();
    testRealtimeDrawAndMuzzle();
    testFinalTrigger();
    testDirectionalImpactCamera();
    testDifficultyAndDamageAttachment();
    testAnimationPipeline();
    testFinalWheelAndSpatialImpact();
    testTrailFinale();
    testImpactAndFollowUp();
    testCombatPresentation();
    testSettlement();
    testDuelCountdownAndReset();
    testBonusStages();
    testFallbackPoseGeometry();
    testFallbackCriticalHit();
    std::cout << "Core tests passed\n";
}
