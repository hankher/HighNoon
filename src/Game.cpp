#define ALLEGRO_UNSTABLE
#include "Game.h"

#include <allegro5/allegro_image.h>
#include <allegro5/allegro_ttf.h>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>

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
    duel.reset(round);
    roundStartScore=duel.score;
    renderer.configure(duel);
    duel.move(duel.mouse);
}

void Game::queueDuel(int round) {
    pendingRound=round;
}

void Game::advanceWonDuel(GameRenderer& renderer) {
    if (duel.round == 9) {
        finalStage = true;
        finalStartScore=duel.score;
        finalIntro = true;
        finalWheel.reset();
        finalist=Character{};
        finalist.pos={263,625};
        ++animationGeneration;
        renderer.configureFinal(finalist);
        wheelTick = 0;
    } else if (duel.round % 2 == 0) {
        bonus.reset(duel.round / 2);
        renderer.configure(bonus);
        ++animationGeneration;
        bonusActive = true;
        } else queueDuel(duel.round+1);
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
        } else if (finalStage && finalWheel.phase()!=FinalWheel::Phase::Lost) {
            duel.score=finalStartScore;
            finalIntro=true;
            finalWheel.reset();
            wheelTick=0;
            finalist=Character{};
            finalist.pos={263,625};
            renderer.configureFinal(finalist);
            ++animationGeneration;
        } else {
            duel.score=finalStage ? 0 : roundStartScore;
            const int round=finalStage ? 1 : duel.round;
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
        newDuel(1,renderer);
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
            finalStage=false;
            if (phase==Phase::Won) menu=true;
            else newDuel(1,renderer);
        } else if (phase==Phase::Loading) {
            const Vec p=duel.mouse;
            if (p.y>=540 && p.y<=600) {
                if (p.x>=415 && p.x<=515) finalWheel.change(-1);
                else if (p.x>=765 && p.x<=865) finalWheel.change(1);
            } else if (p.y>=625 && p.y<=680 && p.x>=470 && p.x<=810)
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
        if (keycode==ALLEGRO_KEY_LEFT) finalWheel.change(-1);
        if (keycode==ALLEGRO_KEY_RIGHT) finalWheel.change(1);
    }
    switch (keycode) {
    case ALLEGRO_KEY_ESCAPE:
        if (menu) return false;
        pause();
        break;
    case ALLEGRO_KEY_ENTER:
        if (finalStage && finalIntro) finalIntro=false;
        else if (!pendingRound && !menu && !paused && !bonusActive && !finalStage && duel.state==State::Win)
            advanceWonDuel(renderer);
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
                       finalStage ? Scene::Finale : bonusActive ? Scene::Bonus : Scene::Duel;
    audio.updateScene(scene,animationGeneration,step);
    if (menu || paused) return;
    if (pendingRound) {
        newDuel(pendingRound,renderer);
        return;
    }
    if (finalStage) {
        using Phase=FinalWheel::Phase;
        const auto events=finalWheel.update(step);
        const auto phase=finalWheel.phase();

        const bool spinning=phase==Phase::Spinning;
        audio.setTension(spinning || phase==Phase::Suspense);
        if (spinning) {
            wheelTick-=step;
            if (wheelTick<=0) {
                audio.play(Event::Tick,.58f,"final-spin");
                wheelTick=.08f+finalWheel.age()*.094f;
            }
        }
        if (events.locked) audio.play(Event::Ready,.75f,"final-stop");
        if (events.fired) audio.play(Event::Shot,1,"final-discharge");
        if (events.shattered) audio.play(Event::Glass,1,"final-glass");
        if (events.won) {
            duel.score*=finalWheel.loaded();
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
    }
}

void Game::drawFrame(GameRenderer& renderer, ALLEGRO_DISPLAY* display, bool muted,StressRun& stress,RuntimeAssets& assets) {
    const bool recording=stress.previewBitmap && (!stress.campaign || finalStage);
    if (recording) al_set_target_bitmap(stress.previewBitmap.get());
    ALLEGRO_TRANSFORM screen;
    al_identity_transform(&screen);
    al_scale_transform(&screen, al_get_display_width(display) / 1280.f,
                       al_get_display_height(display) / 720.f);
    al_use_transform(&screen);
    if (pendingRound) renderer.drawTransition(pendingRound);
    else if (finalStage && finalIntro) renderer.drawFinalIntro(duel.mouse);
    else if (finalStage) renderer.drawFinal(finalWheel,duel.score,scores.best(),finalist);
    else if (bonusActive) renderer.drawBonus(bonus,duel.mouse);
    else renderer.draw(duel,menu,muted,scores.best());
    if (paused) {
        const int points=pendingRound ? 0 : bonusActive ? bonus.score :
                         std::max(0,duel.score-(finalStage ? finalStartScore : roundStartScore));
        renderer.drawPause(pauseSelection,duel.score,scores.best(),points);
    }
    if (recording) {
        captureCombatPreview(stress,renderer,assets);
        al_set_target_backbuffer(display);
        ALLEGRO_TRANSFORM identity;
        al_identity_transform(&identity);
        al_use_transform(&identity);
        al_draw_bitmap(stress.previewBitmap.get(),0,0,0);
    }
    al_flip_display();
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
    const bool qa=std::getenv("HIGHNOON_STRESS_SECONDS") || std::getenv("HIGHNOON_QA");
    scores.open(assets.resolve(qa ? "qa-highscore.txt" : "highscore.txt"));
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

    al_set_new_display_option(ALLEGRO_SAMPLE_BUFFERS, 1, ALLEGRO_SUGGEST);
    al_set_new_display_option(ALLEGRO_SAMPLES, 4, ALLEGRO_SUGGEST);
    al_set_new_display_flags(ALLEGRO_OPENGL | ALLEGRO_PROGRAMMABLE_PIPELINE);
    al_set_new_display_option(ALLEGRO_DEPTH_SIZE,24,ALLEGRO_REQUIRE);
    display.reset(al_create_display(1600, 900));
    timer.reset(al_create_timer(step));
    queue.reset(al_create_event_queue());
    if (!init(display && timer && queue, "Display, timer and queue")) return 2;
    al_set_window_title(display.get(), title);
    al_set_new_bitmap_flags(ALLEGRO_MIN_LINEAR | ALLEGRO_MAG_LINEAR);

    GameRenderer renderer(assets);
    if (!init(renderer.ready(), "Required display assets")) return 6;
    AudioManager audio(assets);
    audio.init();
    loadFeel(assets,audio);
    al_register_event_source(queue.get(), al_get_display_event_source(display.get()));
    al_register_event_source(queue.get(), al_get_timer_event_source(timer.get()));
    al_register_event_source(queue.get(), al_get_mouse_event_source());
    al_register_event_source(queue.get(), al_get_keyboard_event_source());
    duel.reset();
    renderer.configure(duel);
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
        stress.pauseCheck=std::getenv("HIGHNOON_QA_PAUSE_CHECK")!=nullptr;
        stress.neckCheck=std::getenv("HIGHNOON_QA_NECK_CHECK")!=nullptr;
        if (const auto* bonusStage=std::getenv("HIGHNOON_QA_BONUS_STAGE"))
            stress.bonusCheck=std::clamp(std::atoi(bonusStage),0,4);
        if (stress.comparison) duel.setReplaySeed(29);
        {
            if (const char* folder=std::getenv("HIGHNOON_QA_PREVIEW")) {
                stress.preview=assets.resolve(folder);
                std::filesystem::create_directories(stress.preview);
                al_set_new_bitmap_depth(24);
                stress.previewBitmap.reset(al_create_bitmap(al_get_display_width(display.get()),
                                                            al_get_display_height(display.get())));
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
    al_start_timer(timer.get());

    bool running = true, firstFrame = true;
    while (running) {
        ALLEGRO_EVENT event;
        al_wait_for_event(queue.get(), &event);
        switch (event.type) {
        case ALLEGRO_EVENT_DISPLAY_CLOSE:
            running = false;
            break;
        case ALLEGRO_EVENT_DISPLAY_SWITCH_OUT:
            if (!stress.limit) pause();
            move({-100, -100});
            break;
        case ALLEGRO_EVENT_KEY_DOWN:
             running = key(event.keyboard.keycode,audio,renderer,assets);
            break;
        case ALLEGRO_EVENT_MOUSE_LEAVE_DISPLAY:
            move({-100, -100});
            break;
        // 將視窗像素映射至固定的 1280×720 畫面座標，繪圖與輸入共用同一基準。
        case ALLEGRO_EVENT_MOUSE_AXES:
        case ALLEGRO_EVENT_MOUSE_BUTTON_DOWN:
            move({event.mouse.x * 1280.f / al_get_display_width(display.get()),
                  event.mouse.y * 720.f / al_get_display_height(display.get())});
            if (event.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && event.mouse.button == 1)
                 click(audio,renderer);
            break;
        case ALLEGRO_EVENT_TIMER:
            {
            const double started=al_get_time();
            if (stress.limit) stressInput(stress,started,audio,renderer,assets);
            update(audio,renderer);
            drawFrame(renderer, display.get(), audio.isMuted(),stress,assets);
            profiler.sample(started,al_get_time(),!menu && !paused &&
                            (pendingRound || (!bonusActive && !finalStage)));
            if (firstFrame) {
                assets.log() << "First frame presented: " << al_get_display_width(display.get())
                             << 'x' << al_get_display_height(display.get()) << '\n';
                firstFrame = false;
            }
            if (stress.limit && (stress.finished || started-stress.started>=stress.limit)) running=false;
            break;
            }
        }
    }
    al_stop_timer(timer.get());
    if (stress.limit)
        assets.log()<<"Stress ended: wall_sec="<<al_get_time()-stress.started<<" rounds="<<stress.rounds
                    <<" wins="<<stress.wins<<" live_rgba="<<assets.characterBytes()<<'\n';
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
