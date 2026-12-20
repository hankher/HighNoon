#pragma once

#include <algorithm>
#include <array>

enum class EnemyDifficulty { Normal, Hard, Expert };
enum class EnemyRhythm { Deliberate, Pair, Alternating, Countershot };

struct EnemyDifficultyProfile {
    float drawDelay, interval, spread, tracking, recovery, highAim;
    EnemyRhythm rhythm;
};

inline EnemyDifficultyProfile enemyProfile(int round, EnemyDifficulty difficulty) {
    using Rhythm = EnemyRhythm;
    constexpr std::array<EnemyDifficultyProfile,9> profiles{{
        {1.06f,.88f,56,4.0f,.29f,0,   Rhythm::Deliberate},
        { .86f,.68f,43,4.5f,.25f,0,   Rhythm::Pair},
        { .69f,.59f,30,5.7f,.23f,.10f,Rhythm::Alternating},
        { .59f,.52f,24,6.5f,.21f,.12f,Rhythm::Pair},
        { .53f,.47f,20,7.4f,.20f,.25f,Rhythm::Deliberate},
        { .47f,.43f,15,8.6f,.18f,.35f,Rhythm::Alternating},
        { .41f,.39f,12,10.f,.16f,.42f,Rhythm::Pair},
        { .38f,.35f,9,12.f,.14f,.56f,Rhythm::Alternating},
        { .88f,.80f, 3,19.f,.12f,0,   Rhythm::Countershot}
    }};
    auto result=profiles[std::clamp(round,1,9)-1];
    if (difficulty==EnemyDifficulty::Normal) {
        result.drawDelay*=1.28f;
        result.interval*=1.26f;
        result.spread*=1.45f;
        result.tracking*=.75f;
        result.recovery*=1.25f;
        result.highAim*=.50f;
    } else if (difficulty==EnemyDifficulty::Expert) {
        result.drawDelay=std::max(.32f,result.drawDelay*.82f);
        result.interval*=.82f;
        result.spread*=.68f;
        result.tracking*=1.25f;
        result.recovery*=.84f;
        result.highAim=std::min(.88f,result.highAim+.12f);
    }
    return result;
}
