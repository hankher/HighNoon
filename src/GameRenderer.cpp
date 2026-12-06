#include "GameRenderer.h"

#include "CombatEffects.h"
#include <allegro5/allegro_ttf.h>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

namespace {
constexpr float PI = 3.14159265f;
ALLEGRO_COLOR rgb(int r, int g, int b) { return al_map_rgb(r, g, b); }
}

ALLEGRO_BITMAP* GameRenderer::arena(int round) {
    if (round>=2 && round<=int(arenas.size())) {
        auto& image=arenas[round-1];
        if (!image) {
            image=assets.bitmap("assets/arenas/round-"+std::to_string(round)+".jpg");
            if (!image) image=town;
        }
        return image;
    }
    (void)round;
    return town;
 }

void GameRenderer::label(float x, float y, const char* text, ALLEGRO_COLOR color, float scale,
            int align) {
    const ALLEGRO_TRANSFORM previous = *al_get_current_transform();
    ALLEGRO_TRANSFORM transform;
    al_identity_transform(&transform);
    al_scale_transform(&transform, scale*.60f, scale*.60f);
    al_translate_transform(&transform, x, y);
    al_compose_transform(&transform, &previous);
    al_use_transform(&transform);
    al_draw_text(font, color, 0, 0, align, text);
    al_use_transform(&previous);
 }

void GameRenderer::drawDuelCylinder(int ammo, bool hovering, ALLEGRO_COLOR cream) {
    const float targetAngle = (6 - ammo)*PI/3;
    cylinderAngle += (targetAngle - cylinderAngle)*.22f;
    al_draw_filled_circle(85, 635, 61, rgb(16,16,15));
    al_draw_filled_circle(85, 635, 58, rgb(35,35,32));
    al_draw_circle(85, 635, 57, hovering ? rgb(250,205,108) : rgb(155,140,113), 3);
    al_draw_filled_circle(85, 635, 49, rgb(87,85,78));
    for (int chamber = 0; chamber < 6; ++chamber) {
        const float angle = chamber*PI/3 - PI/2 + cylinderAngle;
        const float x = 85 + 31*std::cos(angle);
        const float y = 635 + 31*std::sin(angle);
        al_draw_filled_circle(x, y, 12, rgb(25,25,24));
        if (chamber < ammo) {
            al_draw_filled_circle(x, y, 10, rgb(200,158,72));
            al_draw_filled_circle(x, y, 3, rgb(121,97,57));
        }
    }
    al_draw_filled_circle(85, 635, 8, rgb(150,148,139));
    char text[64];
    std::snprintf(text, sizeof(text), "彈藥 %d / 6", ammo);
    label(155, 610, text, cream, 2, ALLEGRO_ALIGN_LEFT);
    label(155, 639, "滑鼠停留輪盤開始倒數", cream, 1.4f, ALLEGRO_ALIGN_LEFT);
 }

void GameRenderer::drawDuelStatus(const Duel& duel, ALLEGRO_COLOR cream) {
    constexpr std::array<const char*,9> introductions{
        "第一關：初試身手", "第二關：沉著應戰", "第三關：荒野獵人",
        "第四關：沙塵與鋼鐵", "第五關：亡命之徒", "第六關：賞金獵人",
        "第七關：西部警長", "第八關：高手對決", "第九關：傳奇決鬥"
    };
    char countdown[32];
    const char* message = nullptr;
    switch (duel.state) {
        case State::Waiting: message = "準備拔槍"; break;
        case State::Countdown:
            std::snprintf(countdown, sizeof(countdown), "%d", int(std::ceil(duel.countdown)));
            message = countdown;
            break;
        case State::Fighting:
            if (duel.elapsed < .6f) message = "開始！";
            break;
        case State::Resolving: break;
        case State::Win: message = "勝利！"; break;
        case State::Lose: message = "落敗，點擊重新開始"; break;
        case State::Draw: message = "平手，點擊重試"; break;
    }
    if (duel.state == State::Waiting || duel.state == State::Countdown) {
        const auto index = duel.round >= 1 && duel.round <= 8 ? duel.round - 1 : 8;
        label(640, 150, introductions[index], cream, 1.8f);
    }
    if (message) label(640, 205, message, cream, 3);
 }

void GameRenderer::drawContinueButton(Vec mouse, ALLEGRO_COLOR cream) {
    const bool hovered = ContinueButton::contains(mouse);
    al_draw_filled_rounded_rectangle(ContinueButton::left, ContinueButton::top,
        ContinueButton::right, ContinueButton::bottom, 6, 6, hovered ? rgb(149,104,59) : rgb(94,65,39));
    al_draw_rounded_rectangle(ContinueButton::left, ContinueButton::top,
        ContinueButton::right, ContinueButton::bottom, 6, 6, combatEffects::tint(235,200,149,.65f), 1.f);
    label(640, 559, "繼續（Enter）", cream, 1.75f);
 }

void GameRenderer::drawDuelScore(const Duel& duel, ALLEGRO_COLOR cream) {
    al_draw_filled_rounded_rectangle(425,250,855,520,8,8,al_map_rgba(20,15,10,225));
    char line[160];
    std::snprintf(line, sizeof(line), "命中率：%d / %d  +%d", duel.hits, duel.shots, duel.result.accuracy);
    label(640, 275, line, cream, 2);
    std::snprintf(line, sizeof(line), "時間：%.2f 秒  +%d", duel.elapsed, duel.result.speed);
    label(640, 315, line, cream, 2);
    std::snprintf(line, sizeof(line), "剩餘血量：%.0f  +%d", duel.player.hp, duel.result.health);
    label(640, 355, line, cream, 2);
    std::snprintf(line, sizeof(line), "勝利 +%d｜本關 +%d", duel.result.base, duel.result.total());
    label(640, 400, line, cream, 2);
    std::snprintf(line, sizeof(line), "累積分數 %d", duel.score);
    label(640, 455, line, cream, 3);

    drawContinueButton(duel.mouse, cream);
    if (duel.player.gun.ammo > 0) label(640, 613, "點擊戰場可繼續射擊", cream, 1.4f);
 }

void GameRenderer::toggleHitOverlay() {
    hitOverlay=!hitOverlay;
    assets.log()<<"Hit overlay: "<<(hitOverlay ? "enabled" : "disabled")<<'\n';
 }

void GameRenderer::cycleDamage() { characters.cycleDamage(); }

void GameRenderer::recordSlowMotion(bool slow,float scale) {
    assets.log()<<"Slow motion: "<<(slow ? "enter " : "recover ")<<scale<<'\n';
 }

unsigned GameRenderer::consumePartLandings() {
    return realtime.takePartLandings();
}

void GameRenderer::drawPause(int selected,int score,int best,int roundPoints) {
    const auto ink=rgb(245,217,174);
    al_draw_filled_rectangle(0,0,1280,720,al_map_rgba(8,6,5,156));
    al_draw_filled_rounded_rectangle(401,165,879,590,9,9,rgb(39,26,19));
    al_draw_rounded_rectangle(401,165,879,590,9,9,rgb(147,109,70),2);
    char text[96];
    std::snprintf(text,sizeof(text),"累積分數　%d",score);
    label(640,193,text,ink,3.3f);
    std::snprintf(text,sizeof(text),"本關　%d　　歷史最高　%d",roundPoints,best);
    label(640,255,text,ink,1.75f);
    constexpr std::array<const char*,PauseMenu::Count> options{
        "繼續遊戲","重來本關","回主選單"
    };
    for (int row=0;row<PauseMenu::Count;++row) {
        const float top=PauseMenu::top+row*PauseMenu::spacing;
        al_draw_filled_rounded_rectangle(PauseMenu::left,top,PauseMenu::right,top+PauseMenu::height,
                                        5,5,selected==row ? rgb(133,89,53) : rgb(76,52,35));
        label(640,top+10,options[row],ink,1.85f);
    }
    label(640,551,"方向鍵選擇　Enter 確認　Esc 繼續",ink,1.4f);
 }

void GameRenderer::reloadPhysicsSettings() { realtime.reloadPhysicsSettings(); }

// 決鬥與獎勵關使用同一套即時骨架。新關建立時才重設角色。
void GameRenderer::configure(Duel& duel) {
    if (!realtime.reset(duel)) throw std::runtime_error("Cannot load the current duel. See asset_log.txt.");
}

void GameRenderer::configure(Bonus& bonus) {
    if (!realtime.reset(bonus)) throw std::runtime_error("Cannot load the current bonus stage. See asset_log.txt.");
}

void GameRenderer::drawTransition(int round) {
    al_clear_to_color(rgb(28,20,16));
    auto* backdrop=arena(round);
    al_draw_scaled_bitmap(backdrop,0,0,al_get_bitmap_width(backdrop),al_get_bitmap_height(backdrop),0,0,1280,720,0);
    al_draw_filled_rectangle(0,0,1280,720,combatEffects::tint(20,13,9,.68f));
    char stage[72];
    std::snprintf(stage,sizeof(stage),"進入第 %d 關",round);
    label(640,297,stage,rgb(248,219,170),3.6f);
 }

void GameRenderer::rememberScore(ScoreRecord& history,int score) {
    if (!history.update(score)) assets.log()<<"High score write failed\n";
 }

void GameRenderer::configureFinal(Character& actor) {
    characters.configure(actor);
}

void GameRenderer::animateFinal(Character& actor,const FinalWheel& wheel,float dt,unsigned generation) {
    using Phase=FinalWheel::Phase;
    const Phase phase=wheel.phase();
    characters.update(actor,phase==Phase::Won,dt,generation,
                      Vec{600,357},phase==Phase::Loading,phase==Phase::Won);
 }

void GameRenderer::refreshRealtimeAim(Duel& duel) {
    realtime.update(duel,0,true);
}

void GameRenderer::animate(Duel& duel,float dt) {
    realtime.update(duel,dt);
}

void GameRenderer::animate(Bonus& bonus,float dt,Vec mouse) {
    realtime.update(bonus,dt,mouse);
}

void GameRenderer::refreshBonusAim(Bonus& bonus,Vec mouse) {
    realtime.update(bonus,0,mouse,true);
}

void GameRenderer::drawBonus(const Bonus& b,Vec mouse) {
    al_clear_to_color(rgb(39,30,23));
    al_draw_scaled_bitmap(town,0,0,al_get_bitmap_width(town),al_get_bitmap_height(town),0,0,1280,720,0);
    const auto cream=rgb(245,217,174);
    realtime.draw(b,characters.damageLevel());
    if (b.stage==1) westernProps::rack();
    for (const auto& target : b.targets) {
        if (!target.active) continue;
        if (props.available()) props.drawTarget(target,b.stage);
        else {
            const Vec p=target.pos;
            const float r=target.radius;
            if (b.stage<=2) {
                al_draw_filled_rounded_rectangle(p.x-r*.58f,p.y-r*.43f,p.x+r*.58f,p.y+r,5,5,rgb(84,101,68));
                al_draw_filled_rectangle(p.x-r*.19f,p.y-r,p.x+r*.19f,p.y-r*.30f,rgb(106,118,76));
            } else {
                al_draw_filled_circle(p.x,p.y,r,rgb(144,52,33));
                if (b.stage==4) al_draw_circle(p.x,p.y,r*.65f,cream,3);
            }
        }
    }
    for (const auto& piece : b.debris) westernProps::debris(piece);
    for (const auto& projectile : b.bullets) combatEffects::projectile(projectile);
    combatEffects::muzzle(b.player);

    al_draw_filled_rectangle(0,0,1280,110,combatEffects::tint(25,18,12,.82f));
    char buffer[256];
    std::snprintf(buffer,sizeof(buffer),"獎勵關卡 %d：%s｜時間 %02d",b.stage,b.introTitle(),int(std::ceil(b.remaining)));
    label(640,22,buffer,cream,2);
    label(640,58,b.introBody(),rgb(228,201,160),1.45f);
    al_draw_filled_circle(85,635,59,rgb(42,40,36));
    al_draw_circle(85,635,57,b.inside ? cream : rgb(130,120,100),3);
    for (int i=0;i<6;++i) {
        const float a=i*PI/3-PI/2+(6-b.player.gun.ammo)*PI/3;
        al_draw_filled_circle(85+31*std::cos(a),635+31*std::sin(a),12,
                              i<b.player.gun.ammo ? rgb(200,158,72) : rgb(20,20,19));
    }
    std::snprintf(buffer,sizeof(buffer),"彈藥 %d / 6",b.player.gun.ammo);
    label(155,610,buffer,cream,2,ALLEGRO_ALIGN_LEFT);
    if (!b.started) {
        label(640,158,b.introTitle(),cream,3.5f);
        if (b.inside) std::snprintf(buffer,sizeof(buffer),"%d",int(std::ceil(b.countdown)));
        else std::snprintf(buffer,sizeof(buffer),"滑鼠移至左下輪盤準備");
        label(640,272,buffer,cream,2.4f);
    } else if (b.elapsed<.6f) label(640,145,"開始！",cream,4);
    else if (!b.finished) al_draw_circle(mouse.x,mouse.y,12,cream,2);
    if (b.finished) {
        al_draw_filled_rectangle(0,0,1280,720,combatEffects::tint(0,0,0,.63f));
        label(640,270,b.failed ? "挑戰失敗" : "挑戰完成",cream,5);
        std::snprintf(buffer,sizeof(buffer),"%d 分｜命中 %d 次",b.score,b.hits);
        label(640,350,buffer,cream,3);
        label(640,430,"點擊繼續",cream,2);
    }
 }

GameRenderer::GameRenderer(RuntimeAssets& assets) : assets(assets), characters(assets)
 , realtime(assets) {
  if (const char* windows=std::getenv("WINDIR")) {
      const auto systemFont=std::filesystem::u8path(windows)/"Fonts/msjh.ttc";
      font=al_load_ttf_font(systemFont.u8string().c_str(),16,0);
  }
  if (!font) font=al_load_ttf_font(assets.resolve("assets/fonts/NotoSansTC-UI.ttf").u8string().c_str(),16,0);
  if (!font) {
   assets.log() << "Traditional Chinese font unavailable; using Allegro builtin font.\n";
   font = al_create_builtin_font();
  }
  town = assets.bitmap("assets/town.png");
  props = WesternProps(assets.bitmap("assets/western_props.png"));
  if (!props.available()) assets.log() << "Western prop atlas unavailable; using basic silhouettes\n";
 }

GameRenderer::~GameRenderer() { if (font) al_destroy_font(font); }

bool GameRenderer::ready() {
  return font && town && realtime.available();
 }

void GameRenderer::drawFinalIntro(Vec mouse) {
    using combatEffects::tint;
    const auto cream=rgb(245,217,174);
    al_draw_scaled_bitmap(town,0,0,al_get_bitmap_width(town),al_get_bitmap_height(town),0,0,1280,720,0);
    al_draw_filled_rectangle(0,0,1280,720,tint(11,8,7,.83f));
    al_draw_filled_rounded_rectangle(215,124,1065,620,9,9,rgb(32,22,17));
    al_draw_rounded_rectangle(215,124,1065,620,9,9,rgb(139,103,65),2);
    label(640,158,"最終關：俄羅斯輪盤",cream,4.2f);
    label(640,262,"使用畫面上的加減按鈕或左右方向鍵，選擇 1 至 5 發。",cream,2.05f);
    label(640,310,"點擊「開始挑戰」後，輪盤會隨機停在六格之一。",cream,2.05f);
    label(640,358,"抽中空格，累積分數乘上裝彈數。",cream,2.05f);
    label(640,406,"裝彈越多，倍率越高，抽中空格的機率越低。",cream,2.05f);
    label(640,454,"抽中有子彈的格子，本局分數歸零，從第一關重新開始。",cream,2.05f);
    drawContinueButton(mouse, cream);
 }

void GameRenderer::drawFinal(const FinalWheel& wheel,int score,int best,const Character& actor) {
    using Phase=FinalWheel::Phase;
    using combatEffects::tint;
    const auto phase=wheel.phase();
    const auto cream=rgb(245,217,174);
    const float time=wheel.age();
    al_clear_to_color(rgb(22,14,12));
    if (phase==Phase::Breaking || phase==Phase::Lost) {
        brokenDisplay.draw(phase==Phase::Lost ? 1.18f+std::min(time,.8f) : time,town);
        if (phase==Phase::Lost) {
            al_draw_filled_rectangle(0,0,1280,720,tint(9,5,5,.46f));
            al_draw_filled_rounded_rectangle(342,466,938,676,9,9,tint(24,12,12,.88f));
            label(640,484,"你已死亡",rgb(249,167,133),4.2f);
            label(640,548,"命運終結於此。",cream,2.2f);
            al_draw_filled_rounded_rectangle(520,596,760,650,6,6,rgb(116,59,43));
            label(640,610,"重新挑戰",cream,2);
        }
        return;
    }

    al_draw_scaled_bitmap(town,0,0,al_get_bitmap_width(town),al_get_bitmap_height(town),0,0,1280,720,0);
    al_draw_filled_rectangle(0,0,1280,720,tint(11,8,7,.83f));
    if (phase==Phase::Loading) brokenDisplay.reset();
    label(640,52,"俄羅斯輪盤",cream,4.5f);
    if (phase!=Phase::Firing && (phase!=Phase::Suspense || time<.49f)) {
        const float zoom=phase==Phase::Suspense ? 1.08f+smooth01(time/.5f)*.34f :
                         phase==Phase::Won ? 1.16f : 1.08f;
        const ALLEGRO_TRANSFORM previous=*al_get_current_transform();
        ALLEGRO_TRANSFORM camera;
        al_identity_transform(&camera);
        al_translate_transform(&camera,-actor.pos.x,-actor.pos.y);
        al_scale_transform(&camera,zoom,zoom);
        al_translate_transform(&camera,actor.pos.x,actor.pos.y);
        al_compose_transform(&camera,&previous);
        al_use_transform(&camera);
        characters.draw(actor,{600,357});
        al_use_transform(&previous);
    }
    if (phase==Phase::Firing || (phase==Phase::Suspense && time>.23f)) {
        const float approach=phase==Phase::Firing ? 1.f : smooth01((time-.23f)/.45f);
        finalVisual::barrel(approach,phase==Phase::Firing ? std::sin(time*24.f)*.57f : 0.f,props);
        if (phase==Phase::Firing) {
            brokenDisplay.capture();
            finalVisual::discharge(time);
        } else label(640,534,"輪盤已停止",cream,2.7f);
        return;
    }
    const float x=640,y=321;
    al_draw_filled_ellipse(x+7,y+20,160,156,tint(0,0,0,.63f));
    al_draw_filled_circle(x,y,151,rgb(31,29,27));
    al_draw_filled_circle(x-3,y-3,143,rgb(100,88,70));
    al_draw_filled_circle(x,y,135,rgb(56,49,40));
    al_draw_arc(x,y,138,3.32f,2.25f,tint(210,181,137,.86f),3.5f);
    al_draw_circle(x,y,124,rgb(117,100,71),2);
    al_draw_filled_circle(x,y,22,rgb(37,33,27));
    al_draw_circle(x,y,12,rgb(144,119,82),2.8f);
    for(int i=0;i<FinalWheel::slots;++i) {
        const float angle=wheel.angle()+i*FinalWheel::slotStep-PI*.5f;
        const Vec slot{x+88*std::cos(angle),y+88*std::sin(angle)};
        const bool selected=phase==Phase::Suspense && wheel.selected()==i;
        al_draw_filled_circle(slot.x,slot.y,31,rgb(18,17,15));
        al_draw_filled_circle(slot.x,slot.y+2,26,rgb(7,7,7));
        al_draw_circle(slot.x,slot.y,29,selected ? rgb(244,179,102) : rgb(129,109,78),2.1f);
        if (!wheel.occupied(i)) continue;
        const float insertion=smooth01(wheel.insertion(i));
        const Vec start{975,525};
        finalVisual::casing(start+(slot-start)*insertion,.91f+insertion*.39f,insertion>.83f);
    }
    al_draw_filled_triangle(x,177,x-12,150,x+12,150,rgb(218,170,99));
    if (phase==Phase::Won) {
        for(int i=0;i<22;++i) {
            const float angle=i*2.399963f;
            const float distance=155+std::min(time,.9f)*(127+i%3*29.f);
            al_draw_filled_circle(x+std::cos(angle)*distance,y+std::sin(angle)*distance,2.3f,
                                  tint(245,199,107,.69f));
        }
        char result[100];
        label(640,511,"你活了下來",cream,3.5f);
        label(640,555,"你成為了西部傳奇。",cream,2.0f);
        std::snprintf(result,sizeof(result),"最終分數 %d　｜　最高分 %d",score,best);
        label(640,598,result,cream,1.85f);
        label(640,648,"點擊返回選單",cream,1.7f);
        return;
    }
    if (phase!=Phase::Loading) {
        label(640,533,phase==Phase::Spinning ? "輪盤旋轉中……" : "輪盤已停止",cream,2.8f);
        return;
    }
    char stats[128];
    std::snprintf(stats,sizeof(stats),"子彈 %d / 6　｜　分數 ×%d",wheel.loaded(),wheel.loaded());
    label(640,486,stats,cream,2);
    std::snprintf(stats,sizeof(stats),"抽中空位機率 %.1f%%",wheel.successChance()*100);
    label(640,557,stats,cream,1.6f);
    for(int i=0;i<2;++i) {
        const float left=i ? 765.f : 415.f;
        const float center=left+50;
        al_draw_filled_rounded_rectangle(left,540,left+100,600,6,6,rgb(108,74,43));
        al_draw_filled_rectangle(center-13,568,center+13,572,cream);
        if (i) al_draw_filled_rectangle(center-2,557,center+2,583,cream);
    }
    al_draw_filled_rounded_rectangle(470,625,810,680,6,6,rgb(120,65,41));
    label(640,641,"開始挑戰",cream,2.2f);
 }

void GameRenderer::draw(const Duel& d, bool menu, bool muted, int best) {
    al_clear_to_color(rgb(39,30,23));
    auto* backdrop=arena(menu ? 1 : d.round);
    al_draw_scaled_bitmap(backdrop,0,0,al_get_bitmap_width(backdrop),al_get_bitmap_height(backdrop),0,0,1280,720,0);

    // Keep atmospheric dust fixed to the background when the combat camera shakes.
    for (int i = 0; i < 38; ++i) {
        const float x = std::fmod(i*137.31f + d.elapsed*19, 1280.f);
        const float y = 430 + std::fmod(i*37.7f, 170.f);
        al_draw_filled_ellipse(x, y, 2.2f, .75f, combatEffects::tint(217,174,118,.21f));
    }
 if (menu) {
    const auto cream=rgb(245,215,168);
    al_draw_filled_rectangle(0,0,1280,720,al_map_rgba(11,8,6,176));
    label(640,156,"正午決鬥",rgb(251,218,158),5.8f);
    char record[96];
    std::snprintf(record,sizeof(record),"歷史最高分　%d",best);
    label(640,281,record,cream,2.2f);
    const auto button=[&](float left,float right,const char* name) {
        const bool hover=d.mouse.x>=left && d.mouse.x<=right && d.mouse.y>=377 && d.mouse.y<=448;
        al_draw_filled_rounded_rectangle(left,377,right,448,6,6,hover ? rgb(135,80,45) : rgb(82,52,32));
        al_draw_rounded_rectangle(left,377,right,448,6,6,rgb(180,137,82),1.f);
        label((left+right)*.5f,397,name,cream,2.5f);
    };
    button(465,815,"開始");
    constexpr const char* difficultyNames[]{"一般", "困難", "專家"};
    for (int i=0;i<3;++i) {
        const float left=398.f+i*166.f;
        const bool selected=i==static_cast<int>(d.difficulty);
        al_draw_filled_rounded_rectangle(left,480,left+152,523,4,4,
                                         selected ? rgb(145,90,48) : rgb(82,52,32));
        label(left+76,489,difficultyNames[i],cream,1.75f);
    }
    label(640,551,"M：音效　F7：手感　ESC：離開",cream,1.65f);
    return;
 }
 const ALLEGRO_TRANSFORM old = *al_get_current_transform();
 ALLEGRO_TRANSFORM combat;
 al_identity_transform(&combat);
 const Vec offset = d.cameraOffset();
 al_translate_transform(&combat, offset.x, offset.y);
 al_compose_transform(&combat, &old);
 al_use_transform(&combat);
 const auto damage=characters.damageLevel();
 if (damage==DamageVisualState::Normal)
    for (const auto& stain : d.effects.stains()) combatEffects::stain(stain);
 realtime.draw(d,damage);
 if (hitOverlay) {
    characters.drawHitPose(d.player);
    characters.drawHitPose(d.enemy);
 }
 for (const auto& projectile : d.bullets) combatEffects::projectile(projectile);
 for (const auto& p : d.effects.airborne())
    if (damage==DamageVisualState::Normal || p.kind==ParticleKind::GroundDust ||
        p.kind==ParticleKind::ClothDust ||
        (damage==DamageVisualState::Reduced && p.kind==ParticleKind::Blood && p.size<2))
        combatEffects::particle(p);
 if (d.feedback.flash>0 && damage!=DamageVisualState::Off) {
    const auto point=d.feedback.flashPoint;
    const float alpha=(d.feedback.flash/.082f)*(damage==DamageVisualState::Reduced ? .21f : .43f);
    al_draw_filled_circle(point.x,point.y,3.f,combatEffects::tint(246,206,145,alpha));
    al_draw_circle(point.x,point.y,5.f+6.f*(1-d.feedback.flash/.082f),
                   combatEffects::tint(235,172,105,alpha*.53f),1.2f);
 }
 combatEffects::muzzle(d.player);
 combatEffects::muzzle(d.enemy);
 al_use_transform(&old);
 const auto cream = rgb(245,217,174);
 for (int side = 0; side < 2; ++side) {
    const float x = side ? 820.f : 40.f;
    const auto& actor = side ? d.enemy : d.player;
    al_draw_filled_rectangle(x, 42, x + 420, 62, rgb(38,29,23));
    al_draw_filled_rectangle(x + 3, 45, x + 3 + 414*actor.hp/100, 59, rgb(161,56,42));
    label(x, 20, side ? "對手" : "玩家", cream, 2, ALLEGRO_ALIGN_LEFT);
 }
 char round[64];
 std::snprintf(round, sizeof(round), "第 %d / 9 關", d.round);
 label(640, 24, round, cream, 2);
 drawDuelCylinder(d.player.gun.ammo, d.inside, cream);
 drawDuelStatus(d, cream);
 if (d.state == State::Win) drawDuelScore(d, cream);

 if (d.canShoot() && !(d.state == State::Win && ContinueButton::contains(d.mouse))) {
    const Vec aim = d.mouse;
    al_draw_circle(aim.x, aim.y, 12, cream, 1);
    al_draw_line(aim.x - 17, aim.y, aim.x + 17, aim.y, cream, 1);
    al_draw_line(aim.x, aim.y - 17, aim.x, aim.y + 17, cream, 1);
 }
 label(1240, 680, muted ? "M：解除靜音" : "M：靜音", cream, 1.5f, ALLEGRO_ALIGN_RIGHT);
 }
