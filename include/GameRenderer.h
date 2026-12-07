#pragma once
#include <allegro5/allegro_font.h>

#include "Bonus.h"
#include "CharacterRenderer.h"
#include "FinalWheel.h"
#include "FinalWheelVisuals.h"
#include "GameUI.h"
#include "RealtimeDuel.h"
#include "RuntimeAssets.h"
#include "ScoreRecord.h"
#include "TrailFinale.h"
#include "WesternProps.h"

class GameRenderer {
 RuntimeAssets& assets;
 WesternProps props;
 finalVisual::Glass brokenDisplay;
 CharacterRenderer characters;
 RealtimeDuel realtime;
 ALLEGRO_FONT* font=nullptr;
 ALLEGRO_BITMAP* town=nullptr;
 std::array<ALLEGRO_BITMAP*,9> arenas{};
 float cylinderAngle=0;
 bool hitOverlay=false;
    ALLEGRO_BITMAP* arena(int round);
    void label(float x, float y, const char* text, ALLEGRO_COLOR color, float scale = 2,
            int align = ALLEGRO_ALIGN_CENTRE);

    void drawDuelCylinder(int ammo, bool hovering, ALLEGRO_COLOR cream);

    void drawDuelStatus(const Duel& duel, ALLEGRO_COLOR cream);

    void drawDeathResult(const char* result,const char* action,int best);
    void drawTieBreakScene(const FinalWheel& wheel,int score,int best,int round,bool showUI);
    void drawContinueButton(Vec mouse, ALLEGRO_COLOR cream);

    void drawDuelScore(const Duel& duel, ALLEGRO_COLOR cream);


public:
    void toggleHitOverlay();
    void cycleDamage();
    void recordSlowMotion(bool slow,float scale);
    unsigned consumePartLandings();
    void drawPause(int selected,int score,int best,int roundPoints);
    void reloadPhysicsSettings();
    void configure(Duel& duel);
    void configure(Bonus& bonus);
    void drawTransition(int round,bool showUI);
    void rememberScore(ScoreRecord& history,int score);
    void configureFinal(Character& actor);
    void animateFinal(Character& actor,const FinalWheel& wheel,float dt,unsigned generation);
    void refreshRealtimeAim(Duel& duel);
    void animate(Duel& duel,float dt);
    void animate(Bonus& bonus,float dt,Vec mouse);
    void refreshBonusAim(Bonus& bonus,Vec mouse);
    void drawBonus(const Bonus& b,Vec mouse,bool showUI);

    explicit GameRenderer(RuntimeAssets& assets);
    ~GameRenderer();
    bool ready();
    void drawTrailFinale(const TrailFinale& finale,Vec mouse,int best,bool showUI);
    void drawFinalIntro(Vec mouse,bool tieBreak,int round,bool showUI);

    void drawFinal(const FinalWheel& wheel,int score,int best,const Character& actor,int round,bool showUI);

    void draw(const Duel& d,bool menu,bool muted,int best,bool showUI);
};
