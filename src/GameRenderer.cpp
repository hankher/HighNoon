#include "RenderPrimitives.h"
#include "RenderDiagnostics.h"
#include "GameRenderer.h"

#include "CombatEffects.h"
#include <allegro5/allegro_ttf.h>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <stdexcept>

namespace {
constexpr float PI = 3.14159265f;
ALLEGRO_COLOR rgb(int r, int g, int b) { return al_map_rgb(r, g, b); }

// Layer tapered limbs, fabric and a rim light so the gesture reads against a dark arena.
void drawRouletteSilhouette(Vec feet,float facing,float lift,float fall,bool flash) {
    const auto coat=rgb(31,23,19), dark=rgb(18,15,14);
    const auto leather=rgb(40,29,24), rim=rgb(114,84,56);
    const float rotation=fall*1.38f;
    const Vec origin=feet+Vec{-facing*fall*118.f,-fall*12.f};
    const float cosine=std::cos(rotation), sine=std::sin(rotation);
    const auto point=[&](Vec local) {
        return origin+Vec{facing*(local.x*cosine+local.y*sine),-local.x*sine+local.y*cosine};
    };
    const auto shape=[&](std::initializer_list<Vec> outline,ALLEGRO_COLOR color) {
        float vertices[32];
        unsigned count=0;
        for (const auto local:outline) {
            const auto p=point(local);
            vertices[count++]=p.x;
            vertices[count++]=p.y;
        }
        // Allegro expects a consistent winding. Facing the other way mirrors it.
        const unsigned points=count/2;
        float area=0;
        for (unsigned i=0;i<points;++i) {
            const unsigned a=2*i,b=2*((i+1)%points);
            area+=vertices[a]*vertices[b+1]-vertices[b]*vertices[a+1];
        }
        if (area>0) {
            for (unsigned i=0;i<points/2;++i) {
                const unsigned a=2*i,b=2*(points-1-i);
                std::swap(vertices[a],vertices[b]);
                std::swap(vertices[a+1],vertices[b+1]);
            }
        }
        renderPrimitives::filled_polygon(vertices,points,color);
    };
    const auto edge=[&](Vec a,Vec b,float width,ALLEGRO_COLOR color) {
        a=point(a);
        b=point(b);
        renderPrimitives::line(a.x,a.y,b.x,b.y,color,width);
    };
    const auto limb=[&](Vec a,Vec b,float upper,float lower,ALLEGRO_COLOR color) {
        const Vec delta=b-a;
        const Vec normal=Vec{-delta.y,delta.x}*(.5f/std::max(1.f,length(delta)));
        shape({a+normal*upper,b+normal*lower,b-normal*lower,a-normal*upper},color);
    };

    renderPrimitives::filled_ellipse(origin.x,feet.y-1,39+fall*98,8,combatEffects::tint(8,5,4,.42f));
    const Vec rearKnee{-24+16*fall,-46-9*fall}, frontKnee{19+8*fall,-48+4*fall};
    const Vec rearBoot{-30,-12}, frontBoot{31,-13};
    limb({-12,-112},rearKnee,26,18,dark);
    limb(rearKnee,rearBoot,18,15,dark);
    shape({{-40,-34},{-23,-34},{-21,-15},{-9,-8},{-10,-3},{-43,-3},{-44,-9}},dark);
    limb({10,-110},frontKnee,27,18,coat);
    limb(frontKnee,frontBoot,18,15,coat);
    shape({{23,-33},{41,-34},{40,-15},{54,-8},{54,-2},{23,-2},{20,-8}},leather);
    edge({42,-12},{52,-6},1.3f,rim);

    const float lean=8*lift;
    const Vec shoulder{4+lean,-169-3*lift};
    const Vec farElbow{-24-7*fall,-125+20*fall};
    const Vec farHand{-17-21*fall,-103+28*fall};
    limb(shoulder+Vec{-13,4},farElbow,22,16,dark);
    limb(farElbow,farHand,15,11,dark);
    shape({{-16+lean,-171},{-6+lean,-184},{15+lean,-181},{23+lean,-170},
           {22,-144},{19,-120},{26,-95+11*fall},{5,-91},{-8,-100},
           {-28,-97-8*fall},{-23,-121},{-24,-145}},coat);
    edge({23+lean,-170},{22,-144},1.4f,rim);
    edge({12+lean,-178},{4,-153},1.2f,rim);
    edge({21,-119},{24,-98+11*fall},1.1f,rim);
    shape({{-20,-123},{20,-124},{21,-118},{-21,-117}},leather);
    shape({{9,-124},{15,-124},{15,-118},{9,-118}},rim);

    // Raise the near arm and fold it across the active character's own shape.
    const Vec elbow{25+34*lift+16*fall,-130-19*lift+13*fall};
    const Vec hand{24+8*lift+27*fall,-102-77*lift+23*fall};
    limb(shoulder+Vec{7,0},elbow,21,16,leather);
    const auto elbowPoint=point(elbow);
    renderPrimitives::filled_circle(elbowPoint.x,elbowPoint.y,7.7f,leather);
    limb(elbow,hand,16,12,leather);
    edge(elbow+Vec{0,-6},hand+Vec{0,-5},1.25f,rim);
    const auto handPoint=point(hand);
    renderPrimitives::filled_ellipse(handPoint.x,handPoint.y,6,7,coat);
    if (lift>.1f) limb(hand+Vec{5,-4},hand+Vec{11-30*lift,-17},10,7,dark);

    shape({{-7+lean,-179},{11+lean,-179},{13+lean,-192},{0+lean,-200},{-8+lean,-199}},leather);
    shape({{-10+lean,-219},{13+lean,-219},{19+lean,-209},{20+lean,-202},
           {26+lean,-196},{20+lean,-192},{19+lean,-184},{10+lean,-181},
           {1+lean,-186},{-9+lean,-193},{-14+lean,-205}},coat);
    edge({20+lean,-202},{26+lean,-196},1.1f,rim);
    shape({{-18+lean,-219},{-13+lean,-241},{-5+lean,-245},{9+lean,-242},
           {19+lean,-245},{25+lean,-240},{27+lean,-218}},dark);
    shape({{-40+lean,-224},{-30+lean,-227},{-15+lean,-222},{23+lean,-221},
           {43+lean,-225},{45+lean,-219},{33+lean,-215},{-23+lean,-214}},leather);
    edge({-12+lean,-224},{25+lean,-225},1.45f,rim);
    if (flash) {
        const auto light=point(hand+Vec{-16,-15});
        renderPrimitives::filled_circle(light.x,light.y,20,rgb(253,180,97));
        renderPrimitives::filled_circle(light.x,light.y,7,rgb(255,235,187));
    }
}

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
    renderPrimitives::filled_circle(85, 635, 61, rgb(16,16,15));
    renderPrimitives::filled_circle(85, 635, 58, rgb(35,35,32));
    renderPrimitives::circle(85, 635, 57, hovering ? rgb(250,205,108) : rgb(155,140,113), 3);
    renderPrimitives::filled_circle(85, 635, 49, rgb(87,85,78));
    for (int chamber = 0; chamber < 6; ++chamber) {
        const float angle = chamber*PI/3 - PI/2 + cylinderAngle;
        const float x = 85 + 31*std::cos(angle);
        const float y = 635 + 31*std::sin(angle);
        renderPrimitives::filled_circle(x, y, 12, rgb(25,25,24));
        if (chamber < ammo) {
            renderPrimitives::filled_circle(x, y, 10, rgb(200,158,72));
            renderPrimitives::filled_circle(x, y, 3, rgb(121,97,57));
        }
    }
    renderPrimitives::filled_circle(85, 635, 8, rgb(150,148,139));
    char text[64];
    std::snprintf(text, sizeof(text), "剩餘子彈 %d／6", ammo);
    label(155, 610, text, cream, 2, ALLEGRO_ALIGN_LEFT);
    label(155, 639, "將滑鼠停在左下角的輪盤", cream, 1.4f, ALLEGRO_ALIGN_LEFT);
 }

void GameRenderer::drawDuelStatus(const Duel& duel, ALLEGRO_COLOR cream) {
    constexpr std::array<const char*,9> introductions{
        "第一關｜鎮口試槍", "第二關｜法院廣場", "第三關｜峽谷交易站",
        "第四關｜邊境旅店", "第五關｜溪邊金礦", "第六關｜沙漠車站",
        "第七關｜牧牛小鎮", "第八關｜牧場圍欄", "第九關｜山路驛站"
    };
    char countdown[96];
    const char* message = nullptr;
    switch (duel.state) {
        case State::Waiting: message = "準備!"; break;
        case State::Countdown:
            std::snprintf(countdown, sizeof(countdown), "%d", int(std::ceil(duel.countdown)));
            message = countdown;
            break;
        case State::Fighting:
            if (duel.elapsed < .6f) message = "開槍！";
            break;
        case State::Resolving: break;
        case State::Win: message = "你贏了！"; break;
        case State::Lose: message = "戰敗，點一下重新開始"; break;
        case State::Draw:
            message="平手，點一下再戰";
            break;
    }
    if (duel.state == State::Waiting || duel.state == State::Countdown) {
        const auto index = duel.round >= 1 && duel.round <= 8 ? duel.round - 1 : 8;
        label(640, 150, introductions[index], cream, 1.8f);
    }
    if (message) label(640, 205, message, cream, 3);
 }

void GameRenderer::drawContinueButton(Vec mouse, ALLEGRO_COLOR cream) {
    const bool hovered = ContinueButton::contains(mouse);
    renderPrimitives::filled_rounded_rectangle(ContinueButton::left, ContinueButton::top,
        ContinueButton::right, ContinueButton::bottom, 6, 6, hovered ? rgb(149,104,59) : rgb(94,65,39));
    renderPrimitives::rounded_rectangle(ContinueButton::left, ContinueButton::top,
        ContinueButton::right, ContinueButton::bottom, 6, 6, combatEffects::tint(235,200,149,.65f), 1.f);
    label(640, 559, "下一關", cream, 1.75f);
 }

void GameRenderer::drawDeathResult(const char* result,const char* action,int best) {
    const auto border=rgb(173,82,59);
    const auto cream=rgb(249,213,187);
    renderPrimitives::filled_rectangle(0,0,1280,720,combatEffects::tint(11,6,6,.68f));
    renderPrimitives::filled_rounded_rectangle(350,190,930,524,9,9,rgb(34,17,16));
    renderPrimitives::rounded_rectangle(350,190,930,524,9,9,border,2.f);
    renderPrimitives::line(406,269,536,269,border,2.f);
    renderPrimitives::line(744,269,874,269,border,2.f);
    label(640,210,"死亡",rgb(255,178,149),6.7f);
    label(640,335,result,cream,2.1f);
    char record[64];
    std::snprintf(record,sizeof(record),"最高分　%d",best);
    label(640,384,record,cream,1.65f);
    renderPrimitives::filled_rounded_rectangle(451,444,829,499,5,5,rgb(115,54,42));
    label(640,457,action,cream,1.8f);
}

void GameRenderer::drawDuelScore(const Duel& duel, ALLEGRO_COLOR cream) {
    renderPrimitives::filled_rounded_rectangle(425,250,855,520,8,8,al_premul_rgba(20,15,10,225));
    char line[160];
    std::snprintf(line, sizeof(line), "命中 %d／%d 發　+%d", duel.hits, duel.shots, duel.result.accuracy);
    label(640, 275, line, cream, 2);
    std::snprintf(line, sizeof(line), "對戰時間 %.2f 秒　+%d", duel.elapsed, duel.result.speed);
    label(640, 315, line, cream, 2);
    std::snprintf(line, sizeof(line), "剩餘血量 %.0f　+%d", duel.player.hp, duel.result.health);
    label(640, 355, line, cream, 2);
    std::snprintf(line, sizeof(line), "勝利 +%d｜本關得分 +%d", duel.result.base, duel.result.total());
    label(640, 400, line, cream, 2);
    std::snprintf(line, sizeof(line), "總分 %d", duel.score);
    label(640, 455, line, cream, 3);

    drawContinueButton(duel.mouse, cream);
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
    renderPrimitives::filled_rectangle(0,0,1280,720,al_premul_rgba(8,6,5,156));
    renderPrimitives::filled_rounded_rectangle(401,165,879,590,9,9,rgb(39,26,19));
    renderPrimitives::rounded_rectangle(401,165,879,590,9,9,rgb(147,109,70),2);
    char text[96];
    std::snprintf(text,sizeof(text),"總分　%d",score);
    label(640,193,text,ink,3.3f);
    std::snprintf(text,sizeof(text),"本關得分 %d　｜　最高分 %d",roundPoints,best);
    label(640,255,text,ink,1.75f);
    constexpr std::array<const char*,PauseMenu::Count> options{
        "繼續遊戲","重玩本關","回主選單"
    };
    for (int row=0;row<PauseMenu::Count;++row) {
        const float top=PauseMenu::top+row*PauseMenu::spacing;
        renderPrimitives::filled_rounded_rectangle(PauseMenu::left,top,PauseMenu::right,top+PauseMenu::height,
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

void GameRenderer::drawTransition(int round,bool showUI) {
    al_clear_to_color(rgb(28,20,16));
    auto* backdrop=arena(round);
    al_draw_scaled_bitmap(backdrop,0,0,al_get_bitmap_width(backdrop),al_get_bitmap_height(backdrop),0,0,1280,720,0);
    if (!showUI) return;
    renderPrimitives::filled_rectangle(0,0,1280,720,combatEffects::tint(20,13,9,.68f));
    char stage[72];
    std::snprintf(stage,sizeof(stage),"前往第 %d 關",round);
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

void GameRenderer::drawBonus(const Bonus& b,Vec mouse,bool showUI) {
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
                renderPrimitives::filled_rounded_rectangle(p.x-r*.58f,p.y-r*.43f,p.x+r*.58f,p.y+r,5,5,rgb(84,101,68));
                renderPrimitives::filled_rectangle(p.x-r*.19f,p.y-r,p.x+r*.19f,p.y-r*.30f,rgb(106,118,76));
            } else {
                renderPrimitives::filled_circle(p.x,p.y,r,rgb(144,52,33));
                if (b.stage==4) renderPrimitives::circle(p.x,p.y,r*.65f,cream,3);
            }
        }
    }
    for (const auto& piece : b.debris) westernProps::debris(piece);
    for (const auto& projectile : b.bullets) combatEffects::projectile(projectile);
    combatEffects::muzzle(b.player);

    checkRenderErrors("bonus world");
    if (!showUI) return;
    renderPrimitives::filled_rectangle(0,0,1280,110,combatEffects::tint(25,18,12,.82f));
    char buffer[256];
    std::snprintf(buffer,sizeof(buffer),"獎勵關 %d｜%s｜剩餘 %02d 秒",b.stage,b.introTitle(),int(std::ceil(b.remaining)));
    label(640,22,buffer,cream,2);
    label(640,58,b.introBody(),rgb(228,201,160),1.45f);
    renderPrimitives::filled_circle(85,635,59,rgb(42,40,36));
    renderPrimitives::circle(85,635,57,b.inside ? cream : rgb(130,120,100),3);
    for (int i=0;i<6;++i) {
        const float a=i*PI/3-PI/2+(6-b.player.gun.ammo)*PI/3;
        renderPrimitives::filled_circle(85+31*std::cos(a),635+31*std::sin(a),12,
                              i<b.player.gun.ammo ? rgb(200,158,72) : rgb(20,20,19));
    }
    std::snprintf(buffer,sizeof(buffer),"剩餘子彈 %d／6",b.player.gun.ammo);
    label(155,610,buffer,cream,2,ALLEGRO_ALIGN_LEFT);
    if (!b.started) {
        label(640,158,b.introTitle(),cream,3.5f);
        if (b.inside) std::snprintf(buffer,sizeof(buffer),"%d",int(std::ceil(b.countdown)));
        else std::snprintf(buffer,sizeof(buffer),"滑鼠移到左下角的輪盤，等倒數");
        label(640,272,buffer,cream,2.4f);
    } else if (b.elapsed<.6f) label(640,145,"開槍！",cream,4);
    else if (!b.finished) renderPrimitives::circle(mouse.x,mouse.y,12,cream,2);
    if (b.finished) {
        renderPrimitives::filled_rectangle(0,0,1280,720,combatEffects::tint(0,0,0,.63f));
        label(640,270,b.failed ? "挑戰失敗" : "挑戰結束",cream,5);
        std::snprintf(buffer,sizeof(buffer),"得分 %d｜命中 %d 次",b.score,b.hits);
        label(640,350,buffer,cream,3);
        label(640,430,"點一下繼續",cream,2);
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

namespace {
const char* rouletteOpponent(int round) {
    constexpr std::array<const char*,9> names{
        "鎮口槍手", "副警長", "亡命徒", "女亡命徒", "淘金客",
        "賞金獵人", "警長", "牧場主", "驛站護衛"
    };
    return round>=1 && round<=int(names.size()) ? names[round-1] : "對手";
}

std::string rouletteMatchup(int round) {
    return std::string("對決對象　")+rouletteOpponent(round);
}
}

void GameRenderer::drawFinalIntro(Vec mouse,bool tieBreak,int round,bool showUI) {
    using combatEffects::tint;
    const auto cream=rgb(245,217,174);
    al_draw_scaled_bitmap(town,0,0,al_get_bitmap_width(town),al_get_bitmap_height(town),0,0,1280,720,0);
    renderPrimitives::filled_rectangle(0,0,1280,720,tint(11,8,7,.83f));
    if (!showUI) return;
    renderPrimitives::filled_rounded_rectangle(215,124,1065,620,9,9,rgb(32,22,17));
    renderPrimitives::rounded_rectangle(215,124,1065,620,9,9,rgb(139,103,65),2);
    if (tieBreak) {
        label(640,158,"平手五次，俄羅斯輪盤",cream,4.2f);
        label(640,224,rouletteMatchup(round).c_str(),cream,2.35f);
        label(640,284,"用畫面上的 ＋／－ 或左右鍵裝 1 到 5 發，再旋轉彈匣。",cream,2.05f);
        label(640,340,"你先，雙方輪流扣動扳機。",cream,2.05f);
        label(640,396,"賭上性命，直到一人倒下。",cream,2.05f);
        drawContinueButton(mouse,cream);
        return;
    }
    label(640,158,"最終關｜俄羅斯輪盤",cream,4.2f);
    label(640,258,"用畫面上的 ＋／－ 或左右鍵裝 1 到 5 發，再轉盤。",cream,2.05f);
    label(640,324,"轉到空格，總分乘上裝彈數。",cream,2.05f);
    label(640,390,"轉到有子彈的格子，總分歸零，回第一關。",cream,2.05f);
    drawContinueButton(mouse, cream);
 }

void GameRenderer::drawFinal(const FinalWheel& wheel,int score,int best,const Character& actor,int round,bool showUI) {
    using Phase=FinalWheel::Phase;
    using combatEffects::tint;
    const bool tieBreak=wheel.isTieBreak();
    const auto phase=wheel.phase();
    if (tieBreak && phase!=Phase::Loading && phase!=Phase::Spinning) {
        drawTieBreakScene(wheel,score,best,round,showUI);
        return;
    }
    const auto cream=rgb(245,217,174);
    const float time=wheel.age();
    al_clear_to_color(rgb(22,14,12));
    if (phase==Phase::Breaking || phase==Phase::Lost) {
        brokenDisplay.draw(phase==Phase::Lost ? 1.18f+std::min(time,.8f) : time,town);
        if (showUI && phase==Phase::Lost) drawDeathResult("總分歸零。","點擊回第一關",best);
        return;
    }

    auto* backdrop=tieBreak ? arena(round) : town;
    al_draw_scaled_bitmap(backdrop,0,0,al_get_bitmap_width(backdrop),al_get_bitmap_height(backdrop),0,0,1280,720,0);
    renderPrimitives::filled_rectangle(0,0,1280,720,tint(11,8,7,tieBreak ? .65f : .83f));
    if (phase==Phase::Loading && !tieBreak) brokenDisplay.reset();
    if (!showUI) return;
    label(640,52,"俄羅斯輪盤",cream,4.5f);
    if (tieBreak) label(640,113,rouletteMatchup(round).c_str(),cream,2.f);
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
    if (!tieBreak && (phase==Phase::Firing || (phase==Phase::Suspense && time>.23f))) {
        const float approach=phase==Phase::Firing ? 1.f : smooth01((time-.23f)/.45f);
        finalVisual::barrel(approach,phase==Phase::Firing ? std::sin(time*24.f)*.57f : 0.f,props);
        if (phase==Phase::Firing) {
            brokenDisplay.capture();
            finalVisual::discharge(time);
        }
        return;
    }
    const float x=640,y=321;
    renderPrimitives::filled_ellipse(x+7,y+20,160,156,tint(0,0,0,.63f));
    renderPrimitives::filled_circle(x,y,151,rgb(31,29,27));
    renderPrimitives::filled_circle(x-3,y-3,143,rgb(100,88,70));
    renderPrimitives::filled_circle(x,y,135,rgb(56,49,40));
    renderPrimitives::arc(x,y,138,3.32f,2.25f,tint(210,181,137,.86f),3.5f);
    renderPrimitives::circle(x,y,124,rgb(117,100,71),2);
    renderPrimitives::filled_circle(x,y,22,rgb(37,33,27));
    renderPrimitives::circle(x,y,12,rgb(144,119,82),2.8f);
    for(int i=0;i<FinalWheel::slots;++i) {
        const float angle=wheel.angle()+i*FinalWheel::slotStep-PI*.5f;
        const Vec slot{x+88*std::cos(angle),y+88*std::sin(angle)};
        const bool selected=phase==Phase::Suspense && wheel.selected()==i;
        renderPrimitives::filled_circle(slot.x,slot.y,31,rgb(18,17,15));
        renderPrimitives::filled_circle(slot.x,slot.y+2,26,rgb(7,7,7));
        renderPrimitives::circle(slot.x,slot.y,29,selected ? rgb(244,179,102) : rgb(129,109,78),2.1f);
        if ((tieBreak && phase!=Phase::Loading) || !wheel.occupied(i)) continue;
        const float insertion=smooth01(wheel.insertion(i));
        const Vec start{975,525};
        finalVisual::casing(start+(slot-start)*insertion,.91f+insertion*.39f,insertion>.83f);
    }
    renderPrimitives::filled_triangle(x,177,x-12,150,x+12,150,rgb(218,170,99));
    if (phase==Phase::Won) {
        for(int i=0;i<22;++i) {
            const float angle=i*2.399963f;
            const float distance=155+std::min(time,.9f)*(127+i%3*29.f);
            renderPrimitives::filled_circle(x+std::cos(angle)*distance,y+std::sin(angle)*distance,2.3f,
                                  tint(245,199,107,.69f));
        }
        char result[100];
        label(640,511,"你還站著",cream,3.5f);
        label(640,555,"恭喜你贏得成為西部傳奇。",cream,2.0f);
        std::snprintf(result,sizeof(result),"本局總分 %d　｜　最高分 %d",score,best);
        label(640,598,result,cream,1.85f);
        label(640,648,"回主選單",cream,1.7f);
        return;
    }
    if (phase!=Phase::Loading) {
        if (phase==Phase::Spinning) label(640,533,"輪盤轉動中……",cream,2.8f);
        return;
    }
    char stats[128];
    if (tieBreak)
        std::snprintf(stats,sizeof(stats),"已裝 %d／5 發",wheel.loaded());
    else
        std::snprintf(stats,sizeof(stats),"已裝 %d／6 發　｜　總分 ×%d",wheel.loaded(),wheel.loaded());
    label(640,486,stats,cream,2);
    if (tieBreak && !wheel.canSpin())
        label(640,557,wheel.loaded()==0 ? "按 ＋ 裝一發" : "裝彈中……",cream,1.6f);
    else {
        std::snprintf(stats,sizeof(stats),"轉到空格的機率 %.1f%%",wheel.successChance()*100);
        label(640,557,stats,cream,1.6f);
    }
    for(int i=0;i<2;++i) {
        const float left=i ? 765.f : 415.f;
        const float center=left+50;
        renderPrimitives::filled_rounded_rectangle(left,540,left+100,600,6,6,rgb(108,74,43));
        renderPrimitives::filled_rectangle(center-13,568,center+13,572,cream);
        if (i) renderPrimitives::filled_rectangle(center-2,557,center+2,583,cream);
    }
    const auto startColor=wheel.canSpin() ? rgb(120,65,41) : rgb(62,55,48);
    renderPrimitives::filled_rounded_rectangle(470,625,810,680,6,6,startColor);
    label(640,641,"旋轉",cream,2.2f);
 }

void GameRenderer::drawTieBreakScene(const FinalWheel& wheel,int score,int best,int round,bool showUI) {
    using Phase=FinalWheel::Phase;
    using combatEffects::tint;
    const auto phase=wheel.phase();
    const float time=wheel.age();
    const float outcome=wheel.outcomeAge();
    const bool playerActive=wheel.playerTurn();
    const bool won=!playerActive;
    const auto cream=rgb(245,217,174);
    const auto tone=rgb(22,17,15);
    const float pressure=std::min(5u,wheel.turnNumber()-1)/5.f;

    const float sinceCue=outcome-FinalWheel::outcomeCue;
    const float fall=outcome>=0 ? smooth01((sinceCue-.06f)/.92f) : 0.f;
    const float focus=outcome>=0 ? 1.f-fall*.65f :
        phase==Phase::Suspense ? smooth01(time/.83f) :
        phase==Phase::Empty ? 1.f-smooth01(time/.65f) : 0.f;
    const float lift=outcome>=0 ? 1.f-fall :
        phase==Phase::Suspense ? smooth01(time/.52f) :
        phase==Phase::Empty ? 1.f-smooth01(time/.44f) : 0.f;
    const bool flash=outcome>=0 && sinceCue>=0 && sinceCue<.085f;
    const float emptyJolt=phase==Phase::Empty ? std::sin(time*59.f)*std::exp(-time*22.f)*4.f : 0.f;
    const float zoom=1.f+.03f*pressure+.06f*focus;
    const auto previous=*al_get_current_transform();
    ALLEGRO_TRANSFORM camera;
    al_identity_transform(&camera);
    al_translate_transform(&camera,-640,-360);
    al_scale_transform(&camera,zoom,zoom);
    al_translate_transform(&camera,640+emptyJolt,360);
    al_compose_transform(&camera,&previous);
    al_use_transform(&camera);

    auto* backdrop=arena(round);
    al_draw_scaled_bitmap(backdrop,0,0,al_get_bitmap_width(backdrop),al_get_bitmap_height(backdrop),0,0,1280,720,0);
    renderPrimitives::filled_rectangle(0,0,1280,720,tint(34,22,15,.46f+.14f*focus));
    if (outcome<0) {
        const float pulse=.5f+.5f*std::cos(time*(7.f+5.f*pressure));
        renderPrimitives::ellipse(playerActive ? 436.f : 844.f,562,44+3*pulse,9,tint(240,164,84,.28f+.34f*pulse),2.f);
    }
    drawRouletteSilhouette({436,562},1,playerActive ? lift : 0.f,playerActive ? fall : 0.f,flash && playerActive);
    drawRouletteSilhouette({844,562},-1,playerActive ? 0.f : lift,playerActive ? 0.f : fall,flash && !playerActive);
    al_use_transform(&previous);
    renderPrimitives::filled_rectangle(0,0,1280,121,tone);
    renderPrimitives::filled_rectangle(0,589,1280,720,tone);

    if (!showUI) return;
    label(640,15,"俄羅斯輪盤",cream,3.4f);
    label(640,60,rouletteMatchup(round).c_str(),cream,1.8f);
    char turn[96];
    std::snprintf(turn,sizeof(turn),"第 %u 槍　｜　%s",wheel.turnNumber(),
                  playerActive ? "你" : rouletteOpponent(round));
    label(640,91,turn,cream,1.8f);

    if (phase==Phase::PlayerTurn) {
        renderPrimitives::filled_rounded_rectangle(470,625,810,680,6,6,rgb(120,65,41));
        label(640,641,"扣下扳機",cream,2.2f);
    } else if (phase==Phase::Empty) {
        constexpr std::array<const char*,6> playerReactions{
            "真好運！", "運氣真好！", "命真大！",
            "你又躲過一劫！", "今天運氣站在你這邊！", "這一槍沒事！"
        };
        constexpr std::array<const char*,4> opponentReactions{
            "對手真好運！", "對手命真大！", "對手躲過一劫！", "對手這一槍沒事！"
        };
        const unsigned turn=wheel.turnNumber()-1;
        const unsigned initialSlot=(wheel.selected()+FinalWheel::slots-turn)%FinalWheel::slots;
        const unsigned variation=initialSlot+turn/2;
        const char* reaction=playerActive ? playerReactions[variation%playerReactions.size()]
                                          : opponentReactions[variation%opponentReactions.size()];
        label(640,607,reaction,cream,2.4f);
        label(640,656,playerActive ? "換對手" : "換你",cream,1.7f);
    } else if (phase==Phase::Suspense || (outcome>=0 && outcome<FinalWheel::outcomeCue)) {
        label(640,635,playerActive ? "你扣下扳機……" : "對手扣下扳機……",cream,2.4f);
    } else if (outcome>=FinalWheel::outcomeEnd) {
        if (won) {
            char text[96];
            std::snprintf(text,sizeof(text),"存活　+500　｜　總分 %d",score);
            label(640,601,text,cream,2.5f);
            label(640,660,"繼續",cream,1.8f);
        } else {
            drawDeathResult("總分歸零。","點擊回第一關",best);
        }
    }
}

void GameRenderer::draw(const Duel& d,bool menu,bool muted,int best,bool showUI) {
    al_clear_to_color(rgb(39,30,23));
    auto* backdrop=arena(menu ? 1 : d.round);
    al_draw_scaled_bitmap(backdrop,0,0,al_get_bitmap_width(backdrop),al_get_bitmap_height(backdrop),0,0,1280,720,0);

    // Keep atmospheric dust fixed to the background when the combat camera shakes.
    for (int i = 0; i < 38; ++i) {
        const float x = std::fmod(i*137.31f + d.elapsed*19, 1280.f);
        const float y = 430 + std::fmod(i*37.7f, 170.f);
        renderPrimitives::filled_ellipse(x, y, 2.2f, .75f, combatEffects::tint(217,174,118,.21f));
    }
 if (menu) {
    const auto cream=rgb(245,215,168);
    renderPrimitives::filled_rectangle(0,0,1280,720,al_premul_rgba(11,8,6,176));
    label(640,156,"正午決鬥",rgb(251,218,158),5.8f);
    char record[96];
    std::snprintf(record,sizeof(record),"最高分　%d",best);
    label(640,281,record,cream,2.2f);
    const auto button=[&](float left,float right,const char* name) {
        const bool hover=d.mouse.x>=left && d.mouse.x<=right && d.mouse.y>=377 && d.mouse.y<=448;
        renderPrimitives::filled_rounded_rectangle(left,377,right,448,6,6,hover ? rgb(135,80,45) : rgb(82,52,32));
        renderPrimitives::rounded_rectangle(left,377,right,448,6,6,rgb(180,137,82),1.f);
        label((left+right)*.5f,397,name,cream,2.5f);
    };
    button(465,815,"開始對決");
    constexpr const char* difficultyNames[]{"新手", "進階", "傳奇"};
    for (int i=0;i<3;++i) {
        const float left=398.f+i*166.f;
        const bool selected=i==static_cast<int>(d.difficulty);
        renderPrimitives::filled_rounded_rectangle(left,480,left+152,523,4,4,
                                         selected ? rgb(145,90,48) : rgb(82,52,32));
        label(left+76,489,difficultyNames[i],cream,1.75f);
    }
    label(640,551,"M 切換音效　F7 重新載入設定　Esc 離開",cream,1.65f);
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
    renderPrimitives::filled_circle(point.x,point.y,3.f,combatEffects::tint(246,206,145,alpha));
    renderPrimitives::circle(point.x,point.y,5.f+6.f*(1-d.feedback.flash/.082f),
                   combatEffects::tint(235,172,105,alpha*.53f),1.2f);
 }
 combatEffects::muzzle(d.player);
 combatEffects::muzzle(d.enemy);
 al_use_transform(&old);
 checkRenderErrors("duel world");
 if (!showUI) return;
 const auto cream = rgb(245,217,174);
 for (int side = 0; side < 2; ++side) {
    const float x = side ? 820.f : 40.f;
    const auto& actor = side ? d.enemy : d.player;
    renderPrimitives::filled_rectangle(x, 42, x + 420, 62, rgb(38,29,23));
    renderPrimitives::filled_rectangle(x + 3, 45, x + 3 + 414*actor.hp/100, 59, rgb(161,56,42));
    label(x, 20, side ? "對手" : "你", cream, 2, ALLEGRO_ALIGN_LEFT);
 }
 char round[64];
 std::snprintf(round, sizeof(round), "第 %d／9 關", d.round);
 label(640, 24, round, cream, 2);
 drawDuelCylinder(d.player.gun.ammo, d.inside, cream);
 if (d.state==State::Lose && !d.player.alive()) {
    drawDeathResult("本局結束。","點擊回第一關",best);
    return;
 }
 drawDuelStatus(d,cream);
 if (d.state==State::Win) drawDuelScore(d, cream);

 if (d.canShoot() && !(d.state == State::Win && ContinueButton::contains(d.mouse))) {
    const Vec aim = d.mouse;
    renderPrimitives::circle(aim.x, aim.y, 12, cream, 1);
    renderPrimitives::line(aim.x - 17, aim.y, aim.x + 17, aim.y, cream, 1);
    renderPrimitives::line(aim.x, aim.y - 17, aim.x, aim.y + 17, cream, 1);
 }
 label(1240, 680, muted ? "M 開啟音效" : "M 關閉音效", cream, 1.5f, ALLEGRO_ALIGN_RIGHT);
 }
