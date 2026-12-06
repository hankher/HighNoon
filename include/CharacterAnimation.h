#pragma once

#include <array>
#include <filesystem>
#include <istream>
#include <optional>
#include <string>
#include <vector>
#include "AimRig.h"

namespace animation {

enum class State { Ready, Draw, Aim, Recoil, Hit, Fall, Grounded, Idle, Stagger, Kneel, FallForward, Victory, Count };
enum class Layer { Body, UpperArm, Forearm, Count };
enum class Composition { Full, BodyOnly };

const char* name(State state);

struct Pose {
    float extension=0, kick=0, lift=0, collapse=0;
};

struct Key {
    float time;
    Pose pose;
};

struct Region {
    int x=0, y=0, width=0, height=0;
    bool fits(int bitmapWidth, int bitmapHeight) const;
};

struct Sheet {
    std::filesystem::path path;
    Composition composition=Composition::Full;
    Region cell;
    int columns=1, frames=1;
    float fps=1, pivotX=0, pivotY=0, scale=1;
    int views=1, framesPerView=0;
    float minimumPitch=0, pitchSpacing=0;
    std::vector<std::optional<Vec>> muzzle;
    using Body = std::array<Vec,5>;
    std::vector<std::optional<Body>> body;
    std::vector<std::optional<std::array<Vec,12>>> limbs;
    std::vector<std::optional<std::array<Vec,2>>> hat;
    std::vector<std::optional<std::array<Vec,2>>> weapon;
    Region frame(float elapsed, bool loop, int view=0) const;
    std::optional<BakedAim> shotGrid() const;
    bool fits(int bitmapWidth, int bitmapHeight) const;
};

struct Part {
    std::filesystem::path path;
    Region source;
};

struct HatAsset {
    std::filesystem::path path;
    Vec pivot, up;
};

struct Clip {
    float duration=1;
    bool loop=false;
    std::vector<Key> keys;
    std::optional<Sheet> sheet;

    Pose pose(float elapsed) const;
};

inline constexpr auto stateCount=static_cast<std::size_t>(State::Count);
inline constexpr auto layerCount=static_cast<std::size_t>(Layer::Count);

class Library {
public:
    Library();
    const Clip& at(State state) const { return clips[static_cast<std::size_t>(state)]; }
    const std::optional<Part>& part(Layer layer) const { return parts[static_cast<std::size_t>(layer)]; }
    const std::optional<AimRig>& rig() const { return aimRig; }
    const std::optional<HatAsset>& hat() const { return hatAsset; }
    const std::optional<HatAsset>& weapon() const { return weaponAsset; }
    bool fractionalAim() const { return interpolateAim; }
    bool sharedRecoilEdges() const { return reuseAimForRecoil; }
    // A bad manifest leaves the previous library in use.
    bool load(std::istream& manifest, std::string& error);

private:
    std::array<Clip,stateCount> clips;
    std::array<std::optional<Part>,layerCount> parts;
    std::optional<AimRig> aimRig;
    std::optional<HatAsset> hatAsset;
    std::optional<HatAsset> weaponAsset;
    bool interpolateAim=false;
    bool reuseAimForRecoil=false;
};

struct Signals {
    bool armed=false, falling=false, grounded=false;
    int fired=0;
    std::size_t wounds=0;
    float recoil=0;
    bool waiting=false, woundedLeg=false, fallForward=false, victorious=false;
    bool preserveHit=false;
    float blendTime=.072f;
};

class Animator {
public:
    void reset(const Library& library);
    void step(const Library& library, const Signals& input, float dt);

    State state() const { return active; }
    float elapsed() const { return age; }
    float transitionElapsed() const { return blendAge; }
    State fallState() const { return fall; }
    Pose pose() const { return current; }

private:
    State active=State::Ready;
    State fall=State::Fall;
    float age=0, blendAge=1;
    Pose startPose{}, current{};
    int lastFired=0;
    std::size_t lastWounds=0;
    std::optional<State> resumeImpact;
    float resumeAge=0;

    void transition(State next);
};
}
