#define ALLEGRO_UNSTABLE
#include "Game.h"

#include <allegro5/allegro_image.h>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

// 重播透過遊戲原有輸入方法驅動，畫面及物理仍沿用正式事件迴圈。
void Game::stressInput(StressRun& stress,double now,AudioManager& audio,GameRenderer& renderer,RuntimeAssets& assets) {
    if (pendingRound) return;
    if (menu) {
        move({630,411});
        click(audio,renderer);
        if (!stress.preview.empty() && stress.previewRound!=1) newDuel(stress.previewRound,renderer);
        if (stress.neckCheck) renderer.toggleHitOverlay();
        if (stress.trailShot>=0) {
            newDuel(9,renderer);
            duel.score=1200;
            duel.state=State::Win;
            move({640,573});
            click(audio,renderer);
            if (!trailFinale.active()) throw std::runtime_error("Round 9 did not open the trail finale");
            return;
        }
        if (stress.campaign && std::getenv("HIGHNOON_QA_FINALE")) {
            newDuel(9,renderer);
            duel.score=100;
            openFinalWheel(renderer,false);
            return;
        }
        if (stress.tieBreakSlot>=0) {
            newDuel(stress.tieBreakRoundNine ? 9 : 2,renderer);
            duel.score=1200;
        }
        if (stress.bonusCheck) {
            bonus.reset(stress.bonusCheck);
            renderer.configure(bonus);
            bonusActive=true;
            ++animationGeneration;
        }
    }
    if (trailFinale.active() && (stress.trailShot>=0 || stress.campaign)) {
        using Phase=TrailFinale::Phase;
        const bool hit=stress.trailShot!=0;
        if (trailFinale.state()==Phase::Aim) {
            const Vec pastBell=TrailFinale::bellPosition+
                (TrailFinale::bellPosition-TrailFinale::aimShoulder)*.28f;
            move(hit ? pastBell : Vec{720,330});
            click(audio,renderer);
            if (trailFinale.state()!=Phase::Shot) throw std::runtime_error("Final shot was not accepted");
        } else if (trailFinale.state()==Phase::Result && ++stress.checkFrame>=45) {
            const int expected=trailFinale.baseScore()+(hit ? TrailFinale::bellBonus : 0);
            if (duel.score!=expected || trailFinale.hitBell()!=hit)
                throw std::runtime_error("Wrong finale score or bell result");
            assets.log()<<"Trail finale QA: "<<(hit ? "hit" : "miss")<<" score="<<duel.score<<'\n';
            key(ALLEGRO_KEY_ENTER,audio,renderer,assets);
            if (!menu || trailFinale.active()) throw std::runtime_error("Finale did not return to the main menu");
            stress.finished=true;
        }
        return;
    }
    if (stress.tieBreakSlot>=0) {
        using Phase=FinalWheel::Phase;
        if (!finalStage) {
            if (stress.rounds==drawsToTieBreak) {
                const bool shouldWin=stress.tieBreakSlot==5;
                const bool wonContinuation=stress.tieBreakRoundNine ? trailFinale.active()
                                                                   : bonusActive && bonus.stage==1;
                if (tiedDuels!=0 || (shouldWin ? !wonContinuation || duel.score!=1700
                                               : bonusActive || trailFinale.active() || duel.round!=1 || duel.score!=0))
                    throw std::runtime_error("Wrong tie-break continuation or score");
                assets.log()<<"Tie-break QA: "<<(!shouldWin ? "lost, round 1" :
                    stress.tieBreakRoundNine ? "won, trail finale" : "won, bonus 1")
                            <<" score="<<duel.score<<'\n';
                stress.finished=true;
            } else if (duel.state==State::Draw) {
                if (tiedDuels!=++stress.rounds || tiedDuels>=drawsToTieBreak)
                    throw std::runtime_error("Draw was counted incorrectly");
                assets.log()<<"Tie-break QA: draw "<<tiedDuels<<", hp="<<duel.player.hp<<','<<duel.enemy.hp<<'\n';
                click(audio,renderer);
            } else if (stress.tieBreakRoundNine) {
                if (duel.state==State::Waiting || duel.state==State::Countdown) {
                    move({85,635});
                } else if (duel.state==State::Fighting && duel.enemy.hitPose && now>=stress.next &&
                           duel.player.gun.ammo>0 && duel.player.aiWeaponReady) {
                    const auto& torso=duel.enemy.hitPose->segments[1];
                    move(duel.enemy.pos+(torso.a+torso.b)*.5f+duel.cameraOffset());
                    click(audio,renderer);
                    stress.next=now+.32;
                } else if (duel.state==State::Win || duel.state==State::Lose) {
                    assets.log()<<"Round 9 duel ended: hp="<<duel.player.hp<<','<<duel.enemy.hp
                                <<" ammo="<<duel.player.gun.ammo<<','<<duel.enemy.gun.ammo<<'\n';
                    throw std::runtime_error("Round 9 chest-shot replay did not draw");
                }
            } else if (duel.state==State::Waiting) {
                // Exercise the real Duel settlement path with both inventories exhausted.
                duel.player.gun.ammo=duel.enemy.gun.ammo=0;
                if (std::getenv("HIGHNOON_QA_TIE_BREAK_MUTUAL")) {
                    duel.player.hp=duel.enemy.hp=0;
                    duel.player.livePose=duel.enemy.livePose=true;
                }
                duel.state=State::Fighting;
            }
            return;
        }
        if (finalIntro) {
            if (tiedDuels!=drawsToTieBreak || stress.rounds+1!=drawsToTieBreak || finalWheel.loaded()!=0)
                throw std::runtime_error("Tie-break did not start at the draw threshold with an empty cylinder");
            ++stress.rounds;
            assets.log()<<"Tie-break QA: draw "<<tiedDuels<<", opened empty\n";
            key(ALLEGRO_KEY_ENTER,audio,renderer,assets);
            move({640,652});
            click(audio,renderer);
            if (finalWheel.phase()!=Phase::Loading)
                throw std::runtime_error("Empty cylinder accepted");
            return;
        }
        const auto phase=finalWheel.phase();
        if (phase==Phase::Loading) {
            if (finalWheel.loaded()==0) {
                key(ALLEGRO_KEY_RIGHT,audio,renderer,assets);
                key(ALLEGRO_KEY_LEFT,audio,renderer,assets);
                if (finalWheel.loaded()!=0) throw std::runtime_error("Unloading failed");
                move({815,570});
                click(audio,renderer);
                if (finalWheel.loaded()!=1 || finalWheel.canSpin())
                    throw std::runtime_error("Insertion animation was skipped");
            } else if (finalWheel.canSpin()) {
                assets.log()<<"Tie-break QA: loading complete\n";
                beginFinalWheel(stress.tieBreakSlot,audio);
            }
        } else if (phase==Phase::PlayerTurn) {
            assets.log()<<"Tie-break QA: player turn "<<finalWheel.turnNumber()<<'\n';
            move({640,652});
            click(audio,renderer);
            if (finalWheel.phase()!=Phase::Suspense)
                throw std::runtime_error("Player input did not start their turn");
        } else if (phase==Phase::Won || phase==Phase::Lost) {
            const auto turns=stress.tieBreakSlot==0 ? 1u : unsigned(FinalWheel::slots-stress.tieBreakSlot+1);
            if (finalWheel.turnNumber()!=turns || finalWheel.playerTurn()!=(stress.tieBreakSlot!=5))
                throw std::runtime_error("Wrong number of attempts or wrong character fell after the spin");
            if (finalWheel.outcomeAge()<FinalWheel::outcomeEnd) {
                // Verify early clicks cannot skip the outcome animation.
                finishFinalWheel(renderer);
                if (!finalStage) throw std::runtime_error("Outcome animation skipped");
            } else if (finalWheel.outcomeAge()>FinalWheel::outcomeEnd+.05f) {
                finishFinalWheel(renderer);
            }
        }
        return;
    }
    if (stress.audioCycle) {
        const double time=now-stress.started;
        if (time>=.2+.3*stress.checkFrame && stress.checkFrame<3) {
            constexpr int audioKeys[]{ALLEGRO_KEY_F1,ALLEGRO_KEY_F2,ALLEGRO_KEY_F3};
            key(audioKeys[stress.checkFrame++],audio,renderer,assets);
        }
        move(time>=.9 && time<1.4 ? Vec{500,450} : Vec{85,635});
        stress.finished=time>=6.2;
        return;
    }
    if (stress.bonusCheck) {
        if (!bonus.player.physicalPose || ((bonus.stage==2 || bonus.stage==3) && !bonus.assistant.physicalPose))
            throw std::runtime_error("Advanced bonus was not initialized");
        if (!bonus.started) {
            move({85,635});
            return;
        }
        const unsigned frame=++stress.checkFrame;
        constexpr auto highSample=StressRun::highAimSample,lowSample=StressRun::lowAimSample;
        const unsigned sweep=bonus.stage==1 ? lowSample : 0;
        if (sweep && frame<=sweep) {
            move({940,frame<=highSample ? 145.f : 568.f});
            if (bonus.player.hitPose && (frame==32 || frame==highSample || frame==lowSample)) {
                const auto& arm=bonus.player.hitPose->segments[3];
                const float elbow=arm.b.y-arm.a.y;
                if (frame==32 && elbow>6.f)
                    throw std::runtime_error("Physical elbow rose too slowly during the draw");
                if (frame==highSample) stress.highElbow=elbow;
                if (frame==lowSample) {
                    assets.log()<<"Bonus aim sweep: high_elbow_offset="<<stress.highElbow
                                <<" low_elbow_offset="<<elbow<<'\n';
                    if (elbow-stress.highElbow<9.f || stress.highElbow>0.f)
                        throw std::runtime_error("Physical elbow did not rise to the upper aim target");
                }
            }
            return;
        }
        const auto point=bonus.stage==3 && bonus.assistant.hitPose
            ? bonus.assistant.pos+bonus.assistant.hitPose->segments[1].a
            : bonus.targets.front().pos+bonus.targets.front().velocity*.23f;
        if (frame<=34+sweep) move(point);
        if (frame==34+sweep) click(audio,renderer);
        if (frame==105+sweep) {
            if (!bonus.shots || (bonus.stage==3 ? !bonus.failed : bonus.hits==0))
                throw std::runtime_error("Advanced bonus shot did not resolve");
            assets.log()<<"Bonus QA: stage="<<bonus.stage<<" shots="<<bonus.shots<<" hits="<<bonus.hits
                        <<" assistantHit="<<bonus.failed<<'\n';
            stress.finished=true;
        }
        return;
    }
    if (stress.pauseCheck) {
        switch (++stress.checkFrame) {
        case 1:
            duel.score=321;
            roundStartScore=321;
            key(ALLEGRO_KEY_ESCAPE,audio,renderer,assets);
            break;
        case 12:
            if (!paused || duel.score!=321) throw std::runtime_error("Pause scores failed");
            assets.log()<<"Pause QA: scores\n";
            break;
        case 24:
            key(ALLEGRO_KEY_ESCAPE,audio,renderer,assets);
            if (paused) throw std::runtime_error("Pause resume failed");
            assets.log()<<"Pause QA: resume\n";
            break;
        case 36:
            duel.score=521;
            duel.player.hp=34;
            key(ALLEGRO_KEY_ESCAPE,audio,renderer,assets);
            move({640,405});
            click(audio,renderer);
            if (paused || duel.score!=321 || duel.player.hp!=100 || duel.round!=1)
                throw std::runtime_error("Pause restart failed");
            assets.log()<<"Pause QA: restart\n";
            break;
        case 48:
            key(ALLEGRO_KEY_ESCAPE,audio,renderer,assets);
            move({640,475});
            click(audio,renderer);
            if (!menu || paused) throw std::runtime_error("Pause main menu failed");
            assets.log()<<"Pause QA: main menu\n";
            stress.finished=true;
            break;
        }
        return;
    }
    if (stress.castCheck) {
        if (!duel.player.physicalPose || !duel.enemy.physicalPose)
            throw std::runtime_error("Advanced cast was not initialized");
        if (duel.state==State::Waiting || duel.state==State::Countdown) {
            move({85,635});
            return;
        }
        if (!stress.castShot && duel.player.aiWeaponReady && duel.player.liveMuzzle && duel.enemy.hitPose) {
            const auto& torso=duel.enemy.hitPose->segments[1];
            move(duel.enemy.pos+(torso.a+torso.b)*.5f+duel.cameraOffset());
            click(audio,renderer);
            stress.castShot=duel.player.gun.ammo<6;
        }
        if (++stress.checkFrame>=48) {
            if (!stress.castShot || !duel.hits) throw std::runtime_error("Advanced cast shot did not connect");
            assets.log()<<"Cast QA: round="<<duel.round<<" player="<<duel.player.appearance<<" shot\n";
            stress.checkFrame=0;
            stress.castShot=false;
            if (duel.round<9) newDuel(duel.round+1,renderer);
            else stress.finished=true;
        }
        return;
    }
    if (stress.comparison) {
        ++stress.comparisonFrame;
        if (stress.neckCheck && stress.neckSamples<3 && duel.enemy.hitPose) {
            const bool ready=stress.neckSamples==0 ?
                duel.state==State::Waiting || duel.state==State::Countdown :
                stress.neckSamples==1 ? duel.state==State::Fighting && duel.enemy.aiWeaponReady :
                duel.enemy.visualGround.has_value();
            if (ready) {
                const auto& pose=*duel.enemy.hitPose;
                const auto& neck=pose.segments[CharacterHitPose::Neck];
                if (neck.radius<=0) throw std::runtime_error("Neck collider missing");
                const auto axis=neck.b-neck.a;
                const float size=length(axis);
                const auto side=size>.01f ? Vec{-axis.y/size,axis.x/size} : Vec{1,0};
                auto withoutNeck=pose;
                withoutNeck.segments[CharacterHitPose::Neck].radius=0;
                unsigned priorMisses=0;
                for (const float along:{.25f,.50f,.75f}) {
                    const auto center=neck.a+axis*along;
                    const auto delta=side*(neck.radius+2.f);
                    if (!pose.trace(center-delta,center+delta))
                        throw std::runtime_error("Shot crossed the posed neck");
                    if (!withoutNeck.trace(center-delta,center+delta)) ++priorMisses;
                }
                constexpr const char* phases[]{"standing","aiming","grounded"};
                assets.log()<<"Neck QA: "<<phases[stress.neckSamples++]<<" prior_misses="<<priorMisses<<'\n';
            }
        }
        if (duel.state==State::Waiting || duel.state==State::Countdown) {
            move(stress.comparisonFrame<45 ? Vec{460,310} : Vec{85,635});
            return;
        }
        const unsigned frame=stress.fightFrame++;
        constexpr std::array<Vec,6> inputs{{{991,421},{993,424},{996,414},{1010,400},{1001,415},{1010,431}}};
        for (unsigned i=0;i<inputs.size();++i) {
            const unsigned fireAt=24+22*i;
            if (frame+9==fireAt || frame==fireAt) move(inputs[i]);
            if (frame==fireAt) {
                assets.log()<<"AB input: tick="<<frame<<" x="<<inputs[i].x<<" y="<<inputs[i].y<<'\n';
                click(audio,renderer);
            }
        }
        if (!stress.settledFrame && (duel.state==State::Win || duel.state==State::Lose || duel.state==State::Draw)) {
            stress.settledFrame=frame;
            assets.log()<<"AB result: "<<(duel.state==State::Win ? "win" : duel.state==State::Lose ? "lose" : "draw")
                        <<" shots="<<duel.shots<<" hits="<<duel.hits<<" score="<<duel.score<<'\n';
        }
        if (stress.settledFrame && frame>std::max(155u,stress.settledFrame+65u)) stress.finished=true;
        return;
    }
    if (finalStage) {
        using Phase=FinalWheel::Phase;
        if (finalIntro) {
            move({640,573});
            click(audio,renderer);
            return;
        }
        if (finalWheel.phase()==Phase::Loading) {
            if (stress.finalSlot>=0) {
                finalWheel.change(2);
                beginFinalWheel(stress.finalSlot,audio);
            } else { move({640,652}); click(audio,renderer); }
        }
        if ((finalWheel.phase()==Phase::Won || finalWheel.phase()==Phase::Lost) && finalWheel.age()>.80f) {
            const bool won=finalWheel.phase()==Phase::Won;
            assets.log()<<"Campaign QA final: "<<(won ? "won" : "lost")<<" score="<<duel.score
                        <<" best="<<scores.best()<<'\n';
            click(audio,renderer);
            if (!won) assets.log()<<"Campaign QA restart: round="<<duel.round<<" score="<<duel.score
                                  <<" best="<<scores.best()<<'\n';
            stress.finished=true;
        }
        return;
    }
    if (bonusActive) {
        if (bonus.finished) {
            assets.log()<<"Campaign QA bonus: "<<bonus.stage<<" hits="<<bonus.hits<<" score="<<bonus.score<<'\n';
            click(audio,renderer);
        } else if (!bonus.started) move({85,635});
        else if (now>=stress.next && bonus.player.gun.ammo && bonus.bullets.empty()) {
            const auto target=std::find_if(bonus.targets.begin(),bonus.targets.end(),[](const auto& t){return t.active;});
            if (target!=bonus.targets.end()) {
                move(target->pos+target->velocity*.23f);
                click(audio,renderer);
                stress.next=now+.25;
            }
        }
        return;
    }
    if (duel.state==State::Waiting || duel.state==State::Countdown) {
        move({85,635});
        return;
    }
    if (duel.state==State::Fighting && !stress.previewOwn && now>=stress.next && duel.player.gun.ammo) {
        Vec target=duel.enemy.pos+Vec{0,-213};
        if (duel.enemy.hitPose) {
            if ((stress.campaign || !stress.preview.empty()) && duel.round==1) {
                const auto& torso=duel.enemy.hitPose->segments[1];
                target=duel.enemy.pos+(torso.a+torso.b)*.5f;
            } else target=duel.enemy.pos+duel.enemy.hitPose->segments[0].a;
        }
        if (stress.aimHead && duel.enemy.hitPose) {
            const auto& head=duel.enemy.hitPose->segments[0];
            target=duel.enemy.pos+(head.a+head.b)*.5f;
        }
        move(target+duel.cameraOffset());
        click(audio,renderer);
        stress.next=now+.30;
    }
    if (duel.state==State::Win || duel.state==State::Lose || duel.state==State::Draw) {
        if (!stress.preview.empty() && !stress.campaign) return;
        stress.wins+=duel.state==State::Win;
        ++stress.rounds;
        if (stress.repeatRealtime && !stress.campaign) { newDuel(1,renderer); return; }
        if (!stress.campaign) newDuel(duel.round==1 ? 2 : 1,renderer);
        else if (duel.state==State::Win) {
            assets.log()<<"Campaign QA duel won: "<<duel.round<<'\n';
            advanceWonDuel(renderer);
        } else {
            assets.log()<<"Campaign QA duel interrupted: "<<duel.round<<'\n';
            stress.finished=true;
        }
    }
}

void Game::captureCombatPreview(StressRun& stress,GameRenderer& renderer,RuntimeAssets& assets) {
    if (!stress.previewBitmap) return;
    const auto saveNamed=[&](const char* name) {
        const auto path=(stress.preview/name).u8string();
        assets.log()<<"Preview "<<name<<": "<<(al_save_bitmap(path.c_str(),stress.previewBitmap.get()) ? "saved" : "failed")<<'\n';
    };
    const auto save=[&](const char* name) { saveNamed(name); ++stress.previewFrame; };
    if (trailFinale.active()) {
        using Phase=TrailFinale::Phase;
        const auto phase=trailFinale.state();
        const float progress=trailFinale.progress();
        if (phase==Phase::Approach && progress>.72f && stress.previewFrame==0) save("01-approach.png");
        else if (phase==Phase::Aim && stress.previewFrame==1) save("02-bell.png");
        else if (phase==Phase::Shot && trailFinale.age()>=.26f && stress.previewFrame==2) save("03-shot.png");
        else if (phase==Phase::HorseApproach && progress>.76f && stress.previewFrame==3) save("04-horse.png");
        else if (phase==Phase::Mount && progress>.58f && stress.previewFrame==4) save("05-mount.png");
        else if (phase==Phase::Ride && progress>.48f && stress.previewFrame==5) save("06-ride.png");
        else if (phase==Phase::Result && stress.previewFrame==6) save("07-result.png");
        return;
    }
    if (stress.tieBreakSlot>=0) {
        if (!finalStage) {
            if (duel.state==State::Draw && !duel.player.alive() && tiedDuels==1)
                saveNamed("tie-break-mutual-draw.png");
            return;
        }
        if (finalIntro && stress.previewFrame==0) save("tie-break-intro.png");
        else if (!finalIntro && finalWheel.phase()==FinalWheel::Phase::Loading && stress.previewFrame==1)
            save("tie-break-load.png");
        else if (finalWheel.phase()==FinalWheel::Phase::PlayerTurn && stress.previewFrame==2)
            save("tie-break-turn.png");
        else if (finalWheel.phase()==FinalWheel::Phase::Empty && stress.previewFrame==3)
            save("tie-break-empty.png");
        else if (finalWheel.outcomeAge()>=FinalWheel::outcomeCue && stress.previewFrame<=4) {
            saveNamed("tie-break-flash.png");
            stress.previewFrame=5;
        } else if (finalWheel.outcomeAge()>=FinalWheel::outcomeEnd && stress.previewFrame==5)
            save("tie-break-outcome.png");
        return;
    }
    if (stress.bonusCheck) {
        const unsigned sweep=bonus.stage==1 ? StressRun::lowAimSample : 0;
        if (sweep && stress.checkFrame==StressRun::highAimSample) saveNamed("bonus-high-aim.png");
        if (stress.checkFrame==32+sweep) saveNamed("bonus-aim.png");
        if (stress.checkFrame==88+sweep) saveNamed("bonus-result.png");
        return;
    }
    if (stress.pauseCheck) {
        if (stress.checkFrame==6) saveNamed("pause.png");
        return;
    }
    if (stress.castCheck) {
        if (stress.previewFrame<unsigned(duel.round) && duel.state==State::Countdown) {
            const auto name="round-"+std::to_string(duel.round)+".png";
            save(name.c_str());
        }
        return;
    }
    if (stress.comparison) {
        if (stress.neckCheck && stress.previewFrame<stress.neckSamples) {
            constexpr const char* names[]{"neck-standing.png","neck-aiming.png","neck-grounded.png"};
            save(names[stress.previewFrame]);
        }
        if (stress.comparisonFrame%3==0) {
            char name[30];
            std::snprintf(name,sizeof(name),"frame-%05u.jpg",stress.comparisonFrame);
            saveNamed(name);
        }
        return;
    }
    if (stress.campaign) {
        if (!finalStage) return;
        const auto phase=finalWheel.phase();
        if (finalIntro && stress.previewFrame==0) save("final-intro.png");
        else if (!finalIntro && phase==FinalWheel::Phase::Loading && stress.previewFrame==1)
            save("final-loading.png");
        else if (stress.previewFrame==2) {
            if (phase==FinalWheel::Phase::Won) save("final-won.png");
            if (phase==FinalWheel::Phase::Lost) save("final-lost.png");
        }
        return;
    }
    const auto& actor=stress.previewOwn ? duel.player : duel.enemy;
    const auto resolved=stress.previewOwn ? State::Lose : State::Win;
    if (actor.livePose && actor.firedLast!=FinalTriggerPhase::Inactive && !stress.snappedFinal) {
        stress.snappedFinal=true;
        saveNamed("final-trigger.png");
    }
    if (actor.livePose && !actor.alive() && !actor.visualGround && duel.resolve<.80f && !stress.snappedFlight) {
        stress.snappedFlight=true;
        saveNamed("airborne.png");
    }
    switch (stress.previewFrame) {
    case 0: if (!menu && duel.state==State::Countdown) save("01-ready.png"); break;
    case 1: if (duel.state==State::Fighting && duel.elapsed>.14f) save("02-draw.png"); break;
    case 2: if (!actor.marks.empty() && duel.motionDt>0) save("03-first-hit.png"); break;
    case 3: if (actor.marks.size()>1 && duel.motionDt>0) save("04-follow-up.png"); break;
    case 4:
        if (actor.damageState.sleeveDetached || (duel.round==1 && actor.ragdoll.active)
            || (actor.physicalPose && !actor.alive())
            )
            save("05-fall.png");
        break;
    case 5:
        if (actor.landed) {
            save("06-landing.png");
            renderer.toggleHitOverlay();
        }
        break;
    case 6:
        if (duel.state==resolved
            || (duel.state==State::Draw && duel.player.livePose && duel.enemy.livePose)
        ) {
            if (duel.state==State::Draw) assets.log()<<"QA result: mutual knockdown\n";
            save("07-grounded-overlay.png");
            renderer.toggleHitOverlay();
            renderer.cycleDamage();
        }
        break;
    case 7:
        save("08-reduced.png");
        renderer.cycleDamage();
        break;
    case 8:
        save("09-off.png");
        renderer.cycleDamage();
        break;
    case 9:
        save("10-full-restored.png");
        stress.finished=true;
        break;
    }
}
