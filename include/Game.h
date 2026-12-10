#pragma once

#include "AudioManager.h"
#include "FrameProfiler.h"
#include "GameRenderer.h"

#include <filesystem>
#include <memory>

class AimCursor;
class InputProfiler;

class Game {
    Duel duel;
    Bonus bonus;
    bool bonusActive = false;
    unsigned animationGeneration=1;
    bool menu = true, paused = false, finalStage = false, finalIntro = false;
    int pauseSelection=PauseMenu::Resume;
    Vec pausePointer;
    int roundStartScore=0, finalStartScore=0;
    FrameProfiler profiler;
    FinalWheel finalWheel;
    TrailFinale trailFinale;
    float trailHoofTimer=0;
    static constexpr unsigned drawsToTieBreak=3;
    unsigned tiedDuels=0;
    bool tieBreakCuePlayed=false;
    Character finalist;
    int pendingRound=0;
    ScoreRecord scores;
    float wheelTick = 0;
    std::mt19937 rng{std::random_device{}()};
    static constexpr float step = 1.f / 60;
    static constexpr const char* title = "High Noon V0.29 - Tie-break Experiment";

    void loadFeel(RuntimeAssets& assets,AudioManager& audio);

    struct StressRun {
        double limit=0, started=0, next=0;
        unsigned rounds=0, wins=0;
        bool campaign=false, finished=false;
        int finalSlot=-1;
        int trailShot=-1;
        int tieBreakSlot=-1;
        bool tieBreakRoundNine=false;
        std::filesystem::path preview;
        std::unique_ptr<ALLEGRO_BITMAP,decltype(&al_destroy_bitmap)> previewBitmap{nullptr,al_destroy_bitmap};
        unsigned previewFrame=0;
        int previewRound=1;
        bool previewOwn=false, audioCycle=false;
        bool repeatRealtime=false, aimHead=false;
        bool snappedFlight=false, snappedFinal=false;
        bool comparison=false;
        bool castCheck=false,pauseCheck=false,neckCheck=false;
        unsigned neckSamples=0;
        int bonusCheck=0;
        float highElbow=0;
        static constexpr unsigned highAimSample=42,lowAimSample=74;
        unsigned comparisonFrame=0,fightFrame=0,settledFrame=0;
        unsigned checkFrame=0;
        bool castShot=false;
    };

    void stressInput(StressRun& stress,double now,AudioManager& audio,GameRenderer& renderer,RuntimeAssets& assets);

    void move(Vec point);

    void newDuel(int round,GameRenderer& renderer);

    void queueDuel(int round);

    void advanceWonDuel(GameRenderer& renderer);

    void openTrailFinale();
    void updateTrailFinale(AudioManager& audio,GameRenderer& renderer);
    void openFinalWheel(GameRenderer& renderer,bool tieBreak);
    void finishFinalWheel(GameRenderer& renderer);
    void changeFinalLoad(int delta,AudioManager& audio);
    void beginFinalWheel(int slot,AudioManager& audio);

    void pause();

    void resume();

    void pauseAction(int action,GameRenderer& renderer);

    void click(AudioManager& audio,GameRenderer& renderer);

    bool key(int keycode, AudioManager& audio,GameRenderer& renderer,RuntimeAssets& assets);

    void update(AudioManager& audio,GameRenderer& renderer);

    void captureCombatPreview(StressRun& stress,GameRenderer& renderer,RuntimeAssets& assets);

    void drawFrame(GameRenderer& renderer, ALLEGRO_DISPLAY* display, bool muted,StressRun& stress,RuntimeAssets& assets,
                   AimCursor& cursor,InputProfiler& input,bool scriptedPointer);

public:
    int run();
};
