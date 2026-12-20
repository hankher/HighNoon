#define ALLEGRO_UNSTABLE
#include <GL/glew.h>
#include "Game.h"
#include "AimCursor.h"
#include "InputProfiler.h"
#include "RenderDiagnostics.h"
#include "WindowMetrics.h"

#include <allegro5/allegro_image.h>
#include <allegro5/allegro_ttf.h>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>

void Game::loadFeel(RuntimeAssets& assets,AudioManager& audio) {
    std::ifstream input(assets.resolve("assets/gamefeel.cfg"));
    if (input && duel.feel.load(input)) {
        audio.setFeelVolume(duel.feel.volume);
        assets.log()<<"Game feel: loaded, stop_ms="<<duel.feel.hitStop*1000
                    <<" decisive_scale="<<duel.feel.slowScale<<'\n';
    } else assets.log()<<"Game feel: kept current parameters (missing or invalid file)\n";
}

void Game::move(Vec point) {
    if (paused) {
        pausePointer=point;
        const int hovered=PauseMenu::hit(point);
        if (hovered>=0) pauseSelection=hovered;
        return;
    }
    duel.move(point);
    if (bonusActive) bonus.move(point);
}

void Game::newDuel(int round,GameRenderer& renderer) {
    pendingRound=0;
    ++animationGeneration;
    bonusActive = false;
    trailFinale.close();
    if (round!=duel.round) tiedDuels=0;
    duel.reset(round);
    roundStartScore=duel.score;
    renderer.configure(duel);
    duel.move(duel.mouse);
}

void Game::queueDuel(int round) {
    pendingRound=round;
}

void Game::advanceWonDuel(GameRenderer& renderer) {
    tiedDuels=0;
    if (duel.round==9) {
        openTrailFinale();
    } else if (duel.round % 2 == 0) {
        bonus.reset(duel.round / 2);
        renderer.configure(bonus);
        ++animationGeneration;
        bonusActive=true;
    } else {
        queueDuel(duel.round+1);
    }
}

void Game::openTrailFinale() {
    trailFinale.start(duel.score);
    trailHoofTimer=0;
    ++animationGeneration;
}

void Game::updateTrailFinale(AudioManager& audio,GameRenderer& renderer) {
    using Phase=TrailFinale::Phase;
    audio.setTension(false);
    const auto events=trailFinale.update(step);
    if (events.bell) audio.playTrailBell();
    const auto phase=trailFinale.state();
    if (phase==Phase::HorseApproach || phase==Phase::Ride) {
        trailHoofTimer-=step;
        if (trailHoofTimer<=0) {
            audio.play(Event::GroundImpact,.45f,"finale-hoof");
            trailHoofTimer=phase==Phase::Ride ? .24f : .39f;
        }
    } else trailHoofTimer=0;

    if (events.result) {
        duel.score=trailFinale.totalScore();
        renderer.rememberScore(scores,duel.score);
    }
}

void Game::openFinalWheel(GameRenderer& renderer,bool tieBreak) {
    finalStage=true;
    finalIntro=true;
    finalStartScore=duel.score;
    finalWheel.reset(tieBreak);
    tieBreakCuePlayed=false;
    wheelTick=0;
    finalist=Character{};
    finalist.pos={263,625};
    ++animationGeneration;
    renderer.configureFinal(finalist);
}

void Game::finishFinalWheel(GameRenderer& renderer) {
    using Phase=FinalWheel::Phase;
    const auto phase=finalWheel.phase();
    if (phase!=Phase::Won && phase!=Phase::Lost) return;
    const bool tieBreak=finalWheel.isTieBreak();
    if (tieBreak && finalWheel.outcomeAge()<FinalWheel::outcomeEnd) return;
    finalStage=false;
    tiedDuels=0;
    if (phase==Phase::Lost) {
        newDuel(1,renderer);
    } else if (tieBreak) {
        advanceWonDuel(renderer);
    } else {
        menu=true;
    }
}

void Game::changeFinalLoad(int delta,AudioManager& audio) {
    const int previous=finalWheel.loaded();
    finalWheel.change(delta);
    if (finalWheel.isTieBreak() && finalWheel.loaded()!=previous)
        audio.play(Event::Tick,.58f,delta>0 ? "tie-break-load" : "tie-break-unload");
}

void Game::beginFinalWheel(int slot,AudioManager& audio) {
    if (!finalWheel.start(slot)) return;
    wheelTick=0;
    audio.play(Event::Ready,1,"final-load");
}

void Game::pause() {
    if (menu || paused) return;
    paused=true;
    pauseSelection=PauseMenu::Resume;
    pausePointer=duel.mouse;
}

void Game::resume() {
    paused=false;
    move(pausePointer);
}

void Game::pauseAction(int action,GameRenderer& renderer) {
    switch (action) {
    case PauseMenu::Resume:
        resume();
        break;
    case PauseMenu::Restart:
        paused=false;
        if (pendingRound) {
            newDuel(pendingRound,renderer);
        } else if (bonusActive) {
            bonus.reset(bonus.stage);
            renderer.configure(bonus);
            ++animationGeneration;
        } else if (trailFinale.active()) {
            duel.score=trailFinale.baseScore();
            openTrailFinale();
        } else if (finalStage && finalWheel.phase()!=FinalWheel::Phase::Lost) {
            duel.score=finalStartScore;
            openFinalWheel(renderer,finalWheel.isTieBreak());
        } else {
            duel.score=finalStage ? 0 : roundStartScore;
            const int round=finalStage ? 1 : duel.round;
            if (finalStage) tiedDuels=0;
            finalStage=finalIntro=false;
            finalWheel.reset();
            newDuel(round,renderer);
        }
        move(pausePointer);
        break;
    case PauseMenu::MainMenu:
        menu=true;
        paused=bonusActive=finalStage=finalIntro=false;
        pendingRound=0;
        tiedDuels=0;
        trailFinale.close();
        finalWheel.reset();
        move(pausePointer);
        break;
    }
}

void Game::click(AudioManager& audio,GameRenderer& renderer) {
    if (paused) {
        const int action=PauseMenu::hit(pausePointer);
        if (action>=0) pauseAction(action,renderer);
        return;
    }
    if (pendingRound) return;
    if (menu) {
        if (duel.mouse.y>=480 && duel.mouse.y<=523) {
            for (int i=0;i<3;++i) {
                const float left=398.f+i*166.f;
                if (duel.mouse.x>=left && duel.mouse.x<=left+152)
                    duel.difficulty=static_cast<EnemyDifficulty>(i);
            }
            return;
        }
        if (duel.mouse.y<377 || duel.mouse.y>448) return;
        if (duel.mouse.x<465 || duel.mouse.x>815) return;
        menu = paused = finalStage = false;
        duel.score = 0;
        tiedDuels=0;
        newDuel(1,renderer);
        return;
    }
    if (trailFinale.active()) {
        if (trailFinale.state()==TrailFinale::Phase::Result) {
            trailFinale.close();
            menu=true;
        } else if (trailFinale.shoot(duel.mouse)) {
            audio.play(Event::Shot,.9f,"finale-last-shot");
        }
        return;
    }
    if (finalStage) {
        if (finalIntro) {
            if (ContinueButton::contains(duel.mouse)) finalIntro=false;
            return;
        }
        using Phase=FinalWheel::Phase;
        const auto phase=finalWheel.phase();
        if (phase==Phase::Won || phase==Phase::Lost) {
            finishFinalWheel(renderer);
        } else if (phase==Phase::PlayerTurn) {
            const Vec p=duel.mouse;
            if (p.y>=625 && p.y<=680 && p.x>=470 && p.x<=810) finalWheel.pull();
        } else if (phase==Phase::Loading) {
            const Vec p=duel.mouse;
            if (p.y>=540 && p.y<=600) {
                if (p.x>=415 && p.x<=515) changeFinalLoad(-1,audio);
                else if (p.x>=765 && p.x<=865) changeFinalLoad(1,audio);
            } else if (p.y>=625 && p.y<=680 && p.x>=470 && p.x<=810 && finalWheel.canSpin())
                beginFinalWheel(std::uniform_int_distribution<int>(0,FinalWheel::slots-1)(rng),audio);
        }
        return;
    }
    if (bonusActive) {
        if (bonus.finished) {
            duel.score += bonus.score;
            renderer.rememberScore(scores,duel.score);
            queueDuel(duel.round+1);
        } else {
            renderer.refreshBonusAim(bonus,duel.mouse);
            bonus.click(duel.mouse);
        }
        return;
    }
    if (duel.canShoot()) renderer.refreshRealtimeAim(duel);
    switch (duel.state) {
    case State::Win:
        if (ContinueButton::contains(duel.mouse)) advanceWonDuel(renderer);
        else duel.click();
        break;
    case State::Lose:
        tiedDuels=0;
        duel.score = 0;
        newDuel(1,renderer);
        break;
    case State::Draw:
        newDuel(duel.round,renderer);
        break;
    default:
        duel.click();
        break;
    }
}

bool Game::key(int keycode, AudioManager& audio,GameRenderer& renderer,RuntimeAssets& assets) {
    if (paused) {
        if (keycode==ALLEGRO_KEY_ESCAPE) {
            resume();
            return true;
        }
        if (keycode==ALLEGRO_KEY_UP || keycode==ALLEGRO_KEY_DOWN) {
            const int offset=keycode==ALLEGRO_KEY_UP ? PauseMenu::Count-1 : 1;
            pauseSelection=(pauseSelection+offset)%PauseMenu::Count;
            return true;
        }
        if (keycode==ALLEGRO_KEY_ENTER) {
            pauseAction(pauseSelection,renderer);
            return true;
        }
    }
    if (!paused && finalStage && !finalIntro) {
        if (keycode==ALLEGRO_KEY_LEFT) changeFinalLoad(-1,audio);
        if (keycode==ALLEGRO_KEY_RIGHT) changeFinalLoad(1,audio);
    }
    switch (keycode) {
    case ALLEGRO_KEY_ESCAPE:
        if (menu) return false;
        pause();
        break;
    case ALLEGRO_KEY_ENTER:
        if (trailFinale.active()) {
            if (trailFinale.state()==TrailFinale::Phase::Result) click(audio,renderer);
        } else if (finalStage && finalIntro) finalIntro=false;
        else if (finalStage && finalWheel.isTieBreak()) {
            if (finalWheel.canSpin())
                beginFinalWheel(std::uniform_int_distribution<int>(0,FinalWheel::slots-1)(rng),audio);
            else if (!finalWheel.pull()) finishFinalWheel(renderer);
        } else if (!pendingRound && !menu && !paused && !bonusActive && !finalStage) {
            if (duel.state==State::Win) advanceWonDuel(renderer);
            if (duel.state==State::Draw) newDuel(duel.round,renderer);
        }
        break;
    case ALLEGRO_KEY_F1: audio.play(Event::Shot, 1, "F1"); break;
    case ALLEGRO_KEY_F2: audio.play(Event::Ready, 1, "F2"); break;
    case ALLEGRO_KEY_F3: audio.beatSound("F3"); break;
    case ALLEGRO_KEY_F4: renderer.toggleHitOverlay(); break;
    case ALLEGRO_KEY_F7:
        loadFeel(assets,audio);
        renderer.reloadPhysicsSettings();
        break;
    case ALLEGRO_KEY_F8: renderer.cycleDamage(); break;
    case ALLEGRO_KEY_M: audio.toggleMute(); break;
    }
    return true;
}

// 主流程先選擇目前場景，只有作用中的場景能推進模擬與消耗音效事件。
void Game::update(AudioManager& audio,GameRenderer& renderer) {
    using Scene = AudioManager::Scene;
    const auto scene = paused ? Scene::Paused : menu ? Scene::Menu : pendingRound ? Scene::Transition :
                       (finalStage || trailFinale.active()) ? Scene::Finale : bonusActive ? Scene::Bonus : Scene::Duel;
    using RoulettePhase=FinalWheel::Phase;
    const auto roulettePhase=finalWheel.phase();
    const bool roulette=scene==Scene::Finale && !finalIntro && finalWheel.isTieBreak() &&
                        roulettePhase!=RoulettePhase::Loading && roulettePhase!=RoulettePhase::Spinning;
    const bool hush=roulette &&
        ((roulettePhase==RoulettePhase::Suspense && finalWheel.remaining()<.24f) ||
         (roulettePhase==RoulettePhase::Empty && finalWheel.age()<.19f) ||
         (finalWheel.outcomeAge()>=0 && finalWheel.outcomeAge()<FinalWheel::outcomeCue));
    audio.setRouletteTension(roulette ? finalWheel.turnNumber() : 0,hush);
    audio.updateScene(scene,animationGeneration,step);
    if (menu || paused) return;
    if (pendingRound) {
        newDuel(pendingRound,renderer);
        return;
    }
    if (trailFinale.active()) {
        updateTrailFinale(audio,renderer);
    } else if (finalStage) {
        using Phase=FinalWheel::Phase;
        const auto events=finalWheel.update(step);
        const auto phase=finalWheel.phase();

        const bool spinning=phase==Phase::Spinning;
        audio.setTension(spinning || phase==Phase::Suspense || phase==Phase::PlayerTurn);
        if (spinning) {
            wheelTick-=step;
            if (wheelTick<=0) {
                audio.play(Event::Tick,.58f,"final-spin");
                wheelTick=.08f+finalWheel.age()*.094f;
            }
        }
        if (events.locked) audio.play(Event::Ready,.75f,"final-stop");
        if (events.empty) audio.playDryFire();
        const bool tieBreak=finalWheel.isTieBreak();
        if (!tieBreak && events.fired) audio.play(Event::Shot,1,"final-discharge");
        if (!tieBreak && events.shattered) audio.play(Event::Glass,1,"final-glass");
        if (tieBreak && !tieBreakCuePlayed && finalWheel.outcomeAge()>=FinalWheel::outcomeCue) {
            tieBreakCuePlayed=true;
            audio.play(Event::Shot,1,"tie-break-outcome");
        }
        if (events.won) {
            if (tieBreak) duel.score+=500; // 延長賽只給原有的回合基本分。
            else duel.score*=finalWheel.loaded();
            renderer.rememberScore(scores,duel.score);
            audio.play(Event::Win,1,"final");
        }
        if (events.lost) {
            duel.score=0;
            audio.play(Event::Lose,1,"final");
        }
        renderer.animateFinal(finalist,finalWheel,step,animationGeneration);
    } else if (bonusActive) {
        bonus.update(step);
        renderer.animate(bonus,step,duel.mouse);
        if (renderer.consumePartLandings()) audio.play(Event::PartLand,.36f,"bonus-accessory");
        for (auto event : bonus.events) audio.roundEvent(event, "bonus");
        bonus.events.clear();
        audio.setTension(bonus.inside && !bonus.started && !bonus.finished);
    } else {
        const bool wasSlow=duel.feedback.scale<.999f;
        const auto previousState=duel.state;
        duel.update(step);
        const bool slow=duel.feedback.scale<.999f;
        if (wasSlow!=slow) renderer.recordSlowMotion(slow,duel.feedback.scale);
        renderer.animate(duel,duel.motionDt);
        if (renderer.consumePartLandings()) audio.play(Event::PartLand,.36f,"accessory");
        for (auto event : duel.events) {
            audio.roundEvent(event,"duel");
            if (event==Event::Win) renderer.rememberScore(scores,duel.score);
        }
        duel.events.clear();
        audio.setTension(duel.state == State::Countdown);
        // 只在進入結算狀態時計一次，避免停在平手畫面時重複累計。
        if (previousState!=State::Draw && duel.state==State::Draw && ++tiedDuels==drawsToTieBreak)
            openFinalWheel(renderer,true);
    }
}

namespace {
WindowLayout displayLayout(ALLEGRO_DISPLAY* display) {
    auto* backbuffer=al_get_backbuffer(display);
    return WindowLayout::fit(al_get_bitmap_width(backbuffer),al_get_bitmap_height(backbuffer));
}

void beginTarget(ALLEGRO_BITMAP* target,const WindowLayout& layout,bool screenSpace=false) {
    al_set_target_bitmap(target);
    al_reset_clipping_rectangle();
    glActiveTexture(GL_TEXTURE0);
    al_set_render_state(ALLEGRO_DEPTH_TEST,0);
    al_set_render_state(ALLEGRO_WRITE_MASK,ALLEGRO_MASK_RGBA|ALLEGRO_MASK_DEPTH);
    al_set_separate_blender(ALLEGRO_ADD,ALLEGRO_ONE,ALLEGRO_INVERSE_ALPHA,
                            ALLEGRO_ADD,ALLEGRO_ONE,ALLEGRO_INVERSE_ALPHA);
    al_clear_to_color(al_map_rgb(0,0,0));
    al_set_clipping_rectangle(layout.x,layout.y,layout.w,layout.h);
    ALLEGRO_TRANSFORM transform;
    al_identity_transform(&transform);
    if (!screenSpace) {
        al_scale_transform(&transform,layout.scale(),layout.scale());
        al_translate_transform(&transform,layout.x,layout.y);
    }
    al_use_transform(&transform);
}
}

void Game::drawFrame(GameRenderer& renderer, ALLEGRO_DISPLAY* display, bool muted,StressRun& stress,RuntimeAssets& assets,
                     AimCursor& cursor,InputProfiler& input,bool scriptedPointer) {
    const double frameStarted=input.enabled() ? al_get_time() : 0;
    const bool recording=stress.previewBitmap && (!stress.campaign || finalStage || trailFinale.active());
    auto* backbuffer=al_get_backbuffer(display);
    const auto displayArea=displayLayout(display);
    if (displayArea.w<=0 || displayArea.h<=0) return;
    auto* target=recording ? stress.previewBitmap.get() : backbuffer;
    const auto layout=recording ? WindowLayout::fit(al_get_bitmap_width(target),al_get_bitmap_height(target)) : displayArea;
    beginTarget(target,layout);

    // 依序繪製背景、世界與 HUD。暫停時由暫停選單獨占介面層。
    const bool showUI=!paused;
    if (pendingRound) renderer.drawTransition(pendingRound,showUI);
    else if (trailFinale.active()) renderer.drawTrailFinale(trailFinale,duel.mouse,scores.best(),showUI);
    else if (finalStage && finalIntro) renderer.drawFinalIntro(duel.mouse,finalWheel.isTieBreak(),duel.round,showUI);
    else if (finalStage) renderer.drawFinal(finalWheel,duel.score,scores.best(),finalist,duel.round,showUI);
    else if (bonusActive) renderer.drawBonus(bonus,showUI);
    else renderer.draw(duel,menu,muted,scores.best(),showUI);
    checkRenderErrors("scene / HUD");
    if (paused) {
        const int points=pendingRound ? 0 : bonusActive ? bonus.score :
                         std::max(0,duel.score-(finalStage ? finalStartScore : trailFinale.active() ? trailFinale.baseScore() : roundStartScore));
        renderer.drawPause(pauseSelection,duel.score,scores.best(),points);
        checkRenderErrors("pause");
    }
    // 準星在場景與介面繪製後才讀取滑鼠。遊戲判定仍使用各輸入事件自己的座標。
    std::optional<Vec> pointer;
    if (scriptedPointer) {
        if (duel.mouse.x>=0 && duel.mouse.x<1280 && duel.mouse.y>=0 && duel.mouse.y<720)
            pointer=duel.mouse;
    } else {
        ALLEGRO_MOUSE_STATE mouse{};
        al_get_mouse_state(&mouse);
        if (mouse.display==display) pointer=displayArea.aim(mouse.x,mouse.y);
    }
    const double sampled=input.enabled() ? al_get_time() : 0;
    auto shape=AimCursor::Shape::Arrow;
    if (pointer && !paused && !menu && !pendingRound && !finalStage) {
        if (trailFinale.active()) {
            if (trailFinale.state()==TrailFinale::Phase::Aim) shape=AimCursor::Shape::Crosshair;
        } else if (bonusActive) {
            if (bonus.started && !bonus.finished && bonus.elapsed>=.6f) shape=AimCursor::Shape::Ring;
        } else if (duel.canShoot() && !(duel.state==State::Win && ContinueButton::contains(*pointer))) {
            shape=AimCursor::Shape::Crosshair;
        }
    }
    cursor.select(shape);
    if (pointer) cursor.draw(*pointer);
    if (recording) {
        captureCombatPreview(stress,renderer,assets);
        beginTarget(backbuffer,displayArea,true);
        al_draw_scaled_bitmap(target,layout.x,layout.y,layout.w,layout.h,
                              displayArea.x,displayArea.y,displayArea.w,displayArea.h,0);
    }
    const double swapStarted=input.enabled() ? al_get_time() : 0;
    al_flip_display();
    if (input.enabled()) input.frame(frameStarted,sampled,swapStarted,al_get_time());
    checkRenderErrors("present");
}

int Game::run() {
    if (!al_init()) {
        std::fputs("Allegro initialization failed.\n", stderr);
        return 1;
    }
    // 區域物件依建立順序反向釋放，渲染與音訊資源先於 Allegro 系統卸載。
    struct System { ~System() { al_uninstall_system(); } } system;
    std::unique_ptr<ALLEGRO_DISPLAY, decltype(&al_destroy_display)> display(nullptr, al_destroy_display);
    std::unique_ptr<ALLEGRO_TIMER, decltype(&al_destroy_timer)> timer(nullptr, al_destroy_timer);
    std::unique_ptr<ALLEGRO_EVENT_QUEUE, decltype(&al_destroy_event_queue)> queue(nullptr, al_destroy_event_queue);
    RuntimeAssets assets;
    if (!assets.init()) return 5;
    const char* previewSetting=std::getenv("HIGHNOON_PREVIEW_TIE_BREAK");
    const bool previewTieBreak=previewSetting && std::string(previewSetting)=="1";
    const bool previewTrail=std::getenv("HIGHNOON_PREVIEW_TRAIL_FINALE")!=nullptr;
    const bool windowCheck=std::getenv("HIGHNOON_QA_WINDOW_CHECK")!=nullptr;
    const bool qa=windowCheck || previewTieBreak || previewTrail || std::getenv("HIGHNOON_STRESS_SECONDS") || std::getenv("HIGHNOON_QA");
    scores.open(assets.dataPath(qa ? "qa-highscore.txt" : "highscore.txt"));
    assets.log()<<"High score loaded: "<<scores.best()<<'\n';
    const auto init = [&](bool ok, const char* name) {
        assets.log() << name << ": " << (ok ? "OK" : "FAILED") << '\n';
        return ok;
    };
    if (!init(al_install_mouse(), "Mouse") || !init(al_install_keyboard(), "Keyboard") ||
        !init(al_init_primitives_addon(), "Primitives addon") ||
        !init(al_init_font_addon(), "Font addon")) return 1;
    if (!init(al_init_ttf_addon(), "TTF addon")) return 4;
    if (!init(al_init_image_addon(), "Image addon")) return 3;

    const char* vsyncSetting=std::getenv("HIGHNOON_VSYNC");
    const std::string_view vsync=vsyncSetting ? vsyncSetting : "";
    if (vsync=="on" || vsync=="off")
        al_set_new_display_option(ALLEGRO_VSYNC,vsync=="on" ? 1 : 2,ALLEGRO_SUGGEST);
    al_set_new_display_option(ALLEGRO_SAMPLE_BUFFERS, 1, ALLEGRO_SUGGEST);
    al_set_new_display_option(ALLEGRO_SAMPLES, 4, ALLEGRO_SUGGEST);
    int displayFlags=ALLEGRO_OPENGL | ALLEGRO_PROGRAMMABLE_PIPELINE | ALLEGRO_RESIZABLE;
#ifdef __APPLE__
    // Cocoa 選擇 Core Profile。Allegro 的尺寸與滑鼠事件都採 backing pixel。
    displayFlags|=ALLEGRO_OPENGL_3_0;
#else
    if (std::getenv("HIGHNOON_GL_CORE")) {
        displayFlags|=ALLEGRO_OPENGL_3_0 | ALLEGRO_OPENGL_CORE_PROFILE;
        al_set_new_display_option(ALLEGRO_OPENGL_MAJOR_VERSION,3,ALLEGRO_REQUIRE);
        al_set_new_display_option(ALLEGRO_OPENGL_MINOR_VERSION,3,ALLEGRO_REQUIRE);
    }
#endif
    al_set_new_display_flags(displayFlags);
    al_set_new_display_option(ALLEGRO_DEPTH_SIZE,24,ALLEGRO_REQUIRE);
    const auto available=usableScreen();
    const auto initial=WindowLayout::fit(int(available.width*.9f*available.backingScale),
                                         int(available.height*.9f*available.backingScale));
    display.reset(initial.w>=640 ? al_create_display(initial.w,initial.h) : al_create_display(1600,900));
    timer.reset(al_create_timer(step));
    queue.reset(al_create_event_queue());
    if (!init(display && timer && queue, "Display, timer and queue")) return 2;
    al_set_window_title(display.get(), title);
    al_set_window_constraints(display.get(),640,360,0,0);
    al_apply_window_constraints(display.get(),true);
    al_set_new_bitmap_flags(ALLEGRO_MIN_LINEAR | ALLEGRO_MAG_LINEAR);

    GameRenderer renderer(assets);
    if (!init(renderer.ready(), "Required display assets")) return 6;
    RenderDiagnostics renderLog(std::getenv("HIGHNOON_RENDER_DIAGNOSTICS") ? &assets.log() : nullptr);
    renderPrimitives::Stream primitiveStream;
    auto pointerLayout=displayLayout(display.get());
    renderLog.window(display.get(),pointerLayout);
    AudioManager audio(assets);
    audio.init();
    loadFeel(assets,audio);
    al_register_event_source(queue.get(), al_get_display_event_source(display.get()));
    al_register_event_source(queue.get(), al_get_timer_event_source(timer.get()));
    al_register_event_source(queue.get(), al_get_mouse_event_source());
    al_register_event_source(queue.get(), al_get_keyboard_event_source());
    duel.reset();
    renderer.configure(duel);
    if (previewTieBreak) {
        menu=false;
        tiedDuels=drawsToTieBreak;
        openFinalWheel(renderer,true);
        assets.log()<<"Interactive preview: "<<drawsToTieBreak<<"-draw roulette intro\n";
    } else if (previewTrail) {
        menu=false;
        newDuel(9,renderer);
        openTrailFinale();
        assets.log()<<"Interactive preview: last shot finale\n";
    }
    StressRun stress;
    if (const char* setting=std::getenv("HIGHNOON_STRESS_SECONDS"))
        stress.limit=std::clamp(std::strtod(setting,nullptr),0.,3600.);
    if (!std::isfinite(stress.limit)) stress.limit=0;
    if (const char* campaign=std::getenv("HIGHNOON_STRESS_CAMPAIGN"))
        stress.campaign=std::string(campaign)=="1";
    if (stress.campaign) {
        if (const char* slot=std::getenv("HIGHNOON_QA_FINAL_SLOT")) {
            const std::string value=slot;
            if (value=="0" || value=="5") stress.finalSlot=value[0]-'0';
        }
    }
    if (stress.limit>0) {
        if (const char* value=std::getenv("HIGHNOON_QA_DIFFICULTY")) {
            if (std::string(value)=="normal") duel.difficulty=EnemyDifficulty::Normal;
            if (std::string(value)=="expert") duel.difficulty=EnemyDifficulty::Expert;
        }
        stress.audioCycle=std::getenv("HIGHNOON_QA_AUDIO_CYCLE")!=nullptr;
        stress.repeatRealtime=std::getenv("HIGHNOON_QA_REALTIME_LOOP")!=nullptr;
        stress.aimHead=std::getenv("HIGHNOON_QA_HEADSHOT")!=nullptr;
        if (const char* phase=std::getenv("HIGHNOON_QA_FINAL_TRIGGER")) {
            if (std::string(phase)=="falling") duel.setFinalTriggerDiagnostic(FinalTriggerPhase::Falling);
            if (std::string(phase)=="ground") duel.setFinalTriggerDiagnostic(FinalTriggerPhase::Ground);
        }
        stress.comparison=std::getenv("HIGHNOON_QA_DUEL_COMPARE")!=nullptr;
        stress.castCheck=std::getenv("HIGHNOON_QA_CAST_CHECK")!=nullptr;
        if (const char* mode=std::getenv("HIGHNOON_QA_TRAIL_FINALE")) {
            if (std::string(mode)=="hit") stress.trailShot=1;
            if (std::string(mode)=="miss") stress.trailShot=0;
        }
        if (const char* slot=std::getenv("HIGHNOON_QA_TIE_BREAK_SLOT")) {
            if (slot[0]=='0' && slot[1]=='\0') stress.tieBreakSlot=0;
            if (slot[0]=='4' && slot[1]=='\0') stress.tieBreakSlot=4;
            if (slot[0]=='5' && slot[1]=='\0') stress.tieBreakSlot=5;
        }
        stress.tieBreakRoundNine=std::getenv("HIGHNOON_QA_TIE_BREAK_ROUND9")!=nullptr;
        stress.pauseCheck=std::getenv("HIGHNOON_QA_PAUSE_CHECK")!=nullptr;
        stress.neckCheck=std::getenv("HIGHNOON_QA_NECK_CHECK")!=nullptr;
        if (const auto* bonusStage=std::getenv("HIGHNOON_QA_BONUS_STAGE"))
            stress.bonusCheck=std::clamp(std::atoi(bonusStage),0,4);
        if (stress.comparison) duel.setReplaySeed(29);
        {
            if (const char* folder=std::getenv("HIGHNOON_QA_PREVIEW")) {
                stress.preview=assets.dataPath(folder);
                std::filesystem::create_directories(stress.preview);
                al_set_new_bitmap_depth(24);
                stress.previewBitmap.reset(al_create_bitmap(1600,900));
                al_set_new_bitmap_depth(0);
                if (!stress.previewBitmap) {
                    assets.log()<<"Preview target creation failed\n";
                    return 1;
                }
                if (std::getenv("HIGHNOON_QA_BOSS")) stress.previewRound=9;
                stress.previewOwn=std::getenv("HIGHNOON_QA_PREVIEW_PLAYER_HIT")!=nullptr;
            }
        }
        assets.log()<<"QA difficulty: "<<static_cast<int>(duel.difficulty)<<'\n';
        stress.started=al_get_time();
        assets.log()<<"Stress started: requested_sec="<<stress.limit<<'\n';
    }
    const bool diagnoseInput=std::getenv("HIGHNOON_INPUT_DIAGNOSTICS")!=nullptr;
    InputProfiler input(diagnoseInput ? &assets.log() : nullptr);
    if (diagnoseInput)
        assets.log()<<"Input VSync: request="<<(vsync.empty() ? "default" : vsync)
                    <<" allegro_option="<<al_get_display_option(display.get(),ALLEGRO_VSYNC)<<'\n';
    const char* cursorMode=std::getenv("HIGHNOON_CURSOR");
    AimCursor cursor(display.get(),stress.previewBitmap || (cursorMode && std::string_view(cursorMode)=="software"),
                     diagnoseInput ? &assets.log() : nullptr);
    al_start_timer(timer.get());

    const auto refreshWindow=[&] {
        al_set_target_backbuffer(display.get());
        pointerLayout=displayLayout(display.get());
        renderLog.window(display.get(),pointerLayout);
        ALLEGRO_MOUSE_STATE mouse{};
        al_get_mouse_state(&mouse);
        move(mouse.display==display.get() ? pointerLayout.aim(mouse.x,mouse.y).value_or(Vec{-100,-100}) : Vec{-100,-100});
    };
    const auto pointerInput=[&](int x,int y,bool pressed) {
        const auto point=pointerLayout.aim(x,y);
        move(point.value_or(Vec{-100,-100}));
        if (point && pressed) click(audio,renderer);
    };
    const auto toggleFullscreen=[&] {
        const bool fullscreen=(al_get_display_flags(display.get())&ALLEGRO_FULLSCREEN_WINDOW)!=0;
        const bool changed=al_set_display_flag(display.get(),ALLEGRO_FULLSCREEN_WINDOW,!fullscreen);
        if (changed) refreshWindow();
        else assets.log()<<"Fullscreen toggle failed\n";
        return changed;
    };
    unsigned windowFrame=0;
    const auto testWindow=[&] {
        switch (++windowFrame) {
        case 2:
            if (!al_resize_display(display.get(),1100,540)) throw std::runtime_error("Wide window resize failed");
            refreshWindow();
            break;
        case 8:
            if (!menu || pointerLayout.x<=0) throw std::runtime_error("Wide window has no pillarbox");
            pointerInput(pointerLayout.x-1,pointerLayout.y+pointerLayout.h/2,true);
            if (!menu) throw std::runtime_error("Pillarbox accepted a click");
            pointerInput(pointerLayout.x+pointerLayout.w/2,
                         pointerLayout.y+int(410*pointerLayout.scale()),true);
            if (menu) throw std::runtime_error("Scaled start button did not accept a click");
            break;
        case 14:
            if (!al_resize_display(display.get(),950,730)) throw std::runtime_error("Tall window resize failed");
            refreshWindow();
            break;
        case 20:
            if (pointerLayout.y<=0) throw std::runtime_error("Tall window has no letterbox");
            pointerInput(pointerLayout.x+int(85*pointerLayout.scale()),
                         pointerLayout.y+int(635*pointerLayout.scale()),false);
            if (!duel.inside) throw std::runtime_error("Scaled ready zone did not accept the pointer");
            if (!toggleFullscreen()) throw std::runtime_error("Could not enter fullscreen");
            break;
        case 35:
            if (!(al_get_display_flags(display.get())&ALLEGRO_FULLSCREEN_WINDOW) || !toggleFullscreen())
                throw std::runtime_error("Could not leave fullscreen");
            break;
        case 50:
            if ((al_get_display_flags(display.get())&ALLEGRO_FULLSCREEN_WINDOW) ||
                al_get_display_width(display.get())!=950 || al_get_display_height(display.get())!=730)
                throw std::runtime_error("Window size not restored");
            assets.log()<<"Window QA: wide, tall, letterbox input, ready zone, fullscreen passed\n";
            return true;
        }
        return false;
    };
    constexpr unsigned maxEventsPerBatch=512;
    const auto ageMs=[](double timestamp) { return (al_get_time()-timestamp)*1000; };
    bool running=true, firstFrame=true, drawingHalted=false;
    while (running) {
        ALLEGRO_EVENT event{};
        al_wait_for_event(queue.get(),&event);
        unsigned drained=0,ticks=0,moves=0;
        ALLEGRO_MOUSE_EVENT latest{};
        bool pendingDraw=false;
        double updateStarted=0;
        const auto flushMotion=[&] {
            if (!moves) return;
            if (input.enabled()) input.appliedMotion(ageMs(latest.timestamp),moves);
            if (!windowCheck) pointerInput(latest.x,latest.y,false);
            moves=0;
        };
        do {
            ++drained;
            const bool axes=event.type==ALLEGRO_EVENT_MOUSE_AXES || event.type==ALLEGRO_EVENT_MOUSE_WARPED;
            if (axes && input.enabled()) input.motion(ageMs(event.mouse.timestamp));
            if (axes && !event.mouse.dz && !event.mouse.dw) {
                // 槍套邊界會取消倒數。經過邊界的事件保留，區域內的移動才合併。
                const bool readyMatters=!paused && !menu && !pendingRound && !finalStage && !trailFinale.active() &&
                    (bonusActive ? !bonus.started && !bonus.finished : duel.state==State::Waiting || duel.state==State::Countdown);
                if (moves && readyMatters) {
                    const auto was=pointerLayout.aim(latest.x,latest.y);
                    const auto next=pointerLayout.aim(event.mouse.x,event.mouse.y);
                    if ((was && inReadyZone(*was))!=(next && inReadyZone(*next))) flushMotion();
                }
                latest=event.mouse;
                ++moves;
                continue;
            }
            flushMotion();
            switch (event.type) {
            case ALLEGRO_EVENT_DISPLAY_CLOSE:
                running=false;
                pendingDraw=false;
                break;
            case ALLEGRO_EVENT_DISPLAY_SWITCH_OUT:
                if (!stress.limit && !windowCheck) pause();
                move({-100,-100});
                cursor.select(AimCursor::Shape::Arrow);
                break;
            case ALLEGRO_EVENT_DISPLAY_RESIZE:
                if (al_acknowledge_resize(display.get())) refreshWindow();
                break;
            case ALLEGRO_EVENT_DISPLAY_HALT_DRAWING:
                drawingHalted=true;
                al_stop_timer(timer.get());
                al_acknowledge_drawing_halt(display.get());
                break;
            case ALLEGRO_EVENT_DISPLAY_RESUME_DRAWING:
                al_acknowledge_drawing_resume(display.get());
                refreshWindow();
                drawingHalted=false;
                al_start_timer(timer.get());
                break;
            case ALLEGRO_EVENT_KEY_DOWN:
                if (event.keyboard.keycode==ALLEGRO_KEY_F11) toggleFullscreen();
                else running=key(event.keyboard.keycode,audio,renderer,assets);
                if (!running) pendingDraw=false;
                break;
            case ALLEGRO_EVENT_MOUSE_LEAVE_DISPLAY:
                move({-100,-100});
                cursor.select(AimCursor::Shape::Arrow);
                break;
            case ALLEGRO_EVENT_MOUSE_ENTER_DISPLAY:
            case ALLEGRO_EVENT_MOUSE_AXES:
            case ALLEGRO_EVENT_MOUSE_WARPED:
                if (!windowCheck) pointerInput(event.mouse.x,event.mouse.y,false);
                break;
            case ALLEGRO_EVENT_MOUSE_BUTTON_DOWN:
            case ALLEGRO_EVENT_MOUSE_BUTTON_UP: {
                const bool down=event.type==ALLEGRO_EVENT_MOUSE_BUTTON_DOWN;
                if (input.enabled()) input.button(ageMs(event.mouse.timestamp),down);
                if (!windowCheck) pointerInput(event.mouse.x,event.mouse.y,down && event.mouse.button==1);
                break;
            }
            case ALLEGRO_EVENT_TIMER: {
                if (drawingHalted) break;
                const double started=al_get_time();
                if (input.enabled()) input.tick(ageMs(event.timer.timestamp),al_get_timer_count(timer.get())-event.timer.count);
                if (!ticks++) updateStarted=started;
                if (windowCheck) running=!testWindow();
                else if (stress.limit) stressInput(stress,started,audio,renderer,assets);
                update(audio,renderer);
                pendingDraw=true;
                if (stress.limit && (stress.finished || started-stress.started>=stress.limit)) running=false;
                break;
            }
            }
        } while (running && drained<maxEventsPerBatch && al_get_next_event(queue.get(),&event));
        flushMotion();
        if (input.enabled()) input.batch(drained,ticks,drained==maxEventsPerBatch && !al_is_event_queue_empty(queue.get()));
        if (!pendingDraw || drawingHalted) continue;

        // 補跑每個固定模擬步。整批事件處理完才繪製一次，避免用 GPU 重播過期畫面。
        drawFrame(renderer,display.get(),audio.isMuted(),stress,assets,cursor,input,windowCheck || stress.limit>0);
        profiler.sample(updateStarted,al_get_time(),!menu && !paused &&
                        (pendingRound || (!bonusActive && !finalStage && !trailFinale.active())));
        if (firstFrame) {
            assets.log()<<"First frame presented: "<<al_get_display_width(display.get())
                        <<'x'<<al_get_display_height(display.get())<<'\n';
            firstFrame=false;
        }
    }
    al_stop_timer(timer.get());
    if (stress.limit)
        assets.log()<<"Stress ended: wall_sec="<<al_get_time()-stress.started<<" rounds="<<stress.rounds
                    <<" wins="<<stress.wins<<" live_rgba="<<assets.characterBytes()<<'\n';
    input.report();
    profiler.report(assets.log());
    assets.log() << "Normal shutdown\n";
    return 0;
}

int runGame() {
    Game game;
    try {
        return game.run();
    } catch (const std::exception& error) {
        std::cerr << "High Noon: " << error.what() << '\n';
        return 1;
    }
}
