#pragma once
#include <memory>

class Duel;
class Bonus;
class RuntimeAssets;
struct Vec;
enum class DamageVisualState;

class RealtimeDuel {
public:
    explicit RealtimeDuel(RuntimeAssets& assets);
    ~RealtimeDuel();
    bool available() const;
    bool reset(Duel& duel);
    void update(Duel& duel, float dt, bool refreshAim=false);
    void draw(const Duel& duel, DamageVisualState effects);
    unsigned takePartLandings();
    void reloadPhysicsSettings();
    bool reset(Bonus& bonus);
    void update(Bonus& bonus,float dt,Vec target,bool refreshAim=false);
    void draw(const Bonus& bonus,DamageVisualState effects);
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
