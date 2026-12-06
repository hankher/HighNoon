#pragma once

#include "GameVector.h"
#include <allegro5/allegro.h>
#include <algorithm>
#include <array>

enum class CharacterPart { Hat, Weapon, Pouch, Sleeve, Count };
enum class PartState { Attached, Damaged, Hidden, Detached };
enum class DamageVisualState { Normal, Reduced, Off };

struct DetachablePart {
    PartState state=PartState::Attached;
    Vec position, velocity;
    float angle=0, spin=0;
    bool hasPose=false, touchedGround=false;
};

class DetachedPartAnimation {
public:
    DetachablePart& at(CharacterPart part) { return objects[static_cast<std::size_t>(part)]; }
    const DetachablePart& at(CharacterPart part) const { return objects[static_cast<std::size_t>(part)]; }

    void detach(CharacterPart part,float direction) {
        auto& item=at(part);
        if (item.state==PartState::Detached || !item.hasPose) return;
        const bool heavy=part==CharacterPart::Weapon;
        item.state=PartState::Detached;
        const bool pouch=part==CharacterPart::Pouch;
        const bool sleeve=part==CharacterPart::Sleeve;
        item.velocity={direction*(sleeve ? 94.f : pouch ? 81.f : heavy ? 112.f : 155.f),
                       sleeve ? -38.f : pouch ? -47.f : heavy ? -64.f : -170.f};
        item.spin=direction*(sleeve ? 4.8f : heavy ? 8.f : 6.4f);
    }
    bool step(CharacterPart part,float dt,float floor) {
        auto& item=at(part);
        if (item.state!=PartState::Detached || dt<=0 || (item.velocity.x==0 && item.velocity.y==0)) return false;
        item.velocity.y+=(part==CharacterPart::Weapon ? 920.f : 680.f)*dt;
        item.position=item.position+item.velocity*dt;
        item.angle+=item.spin*dt;
        if (item.position.y<floor) return false;
        item.position.y=floor;
        const bool landed=!item.touchedGround;
        item.touchedGround=true;
        const float bounce=part==CharacterPart::Pouch ? .18f : part==CharacterPart::Weapon ? .23f : .31f;
        item.velocity.y=item.velocity.y>48 ? -item.velocity.y*bounce : 0;
        item.velocity.x*=.69f;
        item.spin*=.58f;
        if (std::abs(item.velocity.x)<4) item.velocity.x=0;
        return landed;
    }

private:
    std::array<DetachablePart,static_cast<std::size_t>(CharacterPart::Count)> objects{};
};

class CharacterDamageRenderer {
public:
    static void draw(ALLEGRO_BITMAP* bitmap,Vec pivot,Vec position,float scale,float angle,bool mirror,
                     bool damaged=false) {
        const float x=mirror ? al_get_bitmap_width(bitmap)-pivot.x : pivot.x;
        const auto tint=damaged ? al_map_rgb(224,210,194) : al_map_rgb(255,255,255);
        al_draw_tinted_scaled_rotated_bitmap(bitmap,tint,x,pivot.y,position.x,position.y,scale,scale,angle,
                                             mirror ? ALLEGRO_FLIP_HORIZONTAL : 0);
    }
};
