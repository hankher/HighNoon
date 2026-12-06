#pragma once

#include "CharacterAnimation.h"
#include "CharacterDamageRenderer.h"
#include "Presentation.h"
#include "PoseWarp.h"
#include "RuntimeAssets.h"
#include <allegro5/allegro_primitives.h>
#include <array>
#include <memory>

class CharacterRenderer {
public:
    explicit CharacterRenderer(RuntimeAssets& assets);
    void configure(Character& actor);

    void update(Character& actor,bool armed,float dt,unsigned generation,Vec aim,
                bool waiting=false,bool victory=false,float blendTime=.115f);
    void draw(const Character& actor,Vec aim);
    void drawShadow(float x,float y,float width);
    DamageVisualState damageLevel() const { return damage; }
    void cycleDamage();
    void drawHitPose(const Character& actor);

private:
    struct Art {
        animation::Library library;
        std::vector<RuntimeAssets::Texture> textures;
        std::array<ALLEGRO_BITMAP*,animation::stateCount> sheets{};
        ALLEGRO_BITMAP* hat=nullptr;
        ALLEGRO_BITMAP* weapon=nullptr;
        ALLEGRO_BITMAP* sleeve=nullptr;
        ALLEGRO_BITMAP* holster=nullptr;
        std::array<ALLEGRO_BITMAP*,animation::stateCount> sleeveMask{};
        float sleeveRotation=0;
        bool attempted=false;
    };
    struct Playback {
        animation::Animator animator;
        unsigned generation=0;
        std::size_t wounds=0;
        DetachedPartAnimation parts;
        std::optional<std::array<Vec,6>> previous, blendFrom;
        float blendTime=.115f;
    };
    struct Drawing {
        ALLEGRO_BITMAP* bitmap=nullptr;
        const animation::Sheet* sheet=nullptr;
        animation::Region frame;
        int index=0;
        int adjacent=0;
        float blend=0;
        PoseWarp warp;
        PoseWarp transition;
        const HitReactionController* reaction=nullptr;
        bool fallen=false;
        float footLock=0;
    };

    RuntimeAssets& assets;
    ALLEGRO_BITMAP* pouch=nullptr;
    DamageVisualState damage=DamageVisualState::Normal;
    Art artwork;
    Playback actorPlayback;
    std::vector<ALLEGRO_VERTEX> mesh;

    Art& getArt();
    bool loadArt(Art& current,const std::filesystem::path& file);
    Drawing currentSheet(const Art& art,const Playback& playback,
                         const Character& actor,bool own,Vec target) const;
    void drawSheet(const Drawing& drawing,Vec pivot,bool mirror);
    void syncHitPose(Character& actor,const Drawing& drawing,bool mirror);
    static Vec anchor(const Drawing& drawing,Vec point,bool mirror);
    static std::optional<std::array<Vec,6>> landmarks(const Drawing& drawing);
    static std::optional<std::array<Vec,2>> attachments(const Drawing& drawing,
                                                           CharacterPart type,bool mirror);
};
