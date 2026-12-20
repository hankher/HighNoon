#include "RenderPrimitives.h"
#include "CharacterRenderer.h"
#include "CombatEffects.h"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <stdexcept>

namespace {
constexpr float PI=3.14159265f;
constexpr std::array<CharacterPart,3> costume{CharacterPart::Hat,CharacterPart::Weapon,CharacterPart::Pouch};
}

CharacterRenderer::CharacterRenderer(RuntimeAssets& source) : assets(source) {
    pouch=assets.bitmap("assets/animation/finale/pouch.png");
    mesh.reserve(24*32*6);
}

void CharacterRenderer::configure(Character& actor) {
    // 終幕只用原有警長圖集，九場決鬥的模型由 RealtimeDuel 管理。
    const auto& library=getArt().library;
    actor.aimRig=library.rig();
}

CharacterRenderer::Art& CharacterRenderer::getArt() {
    if (!artwork.attempted) {
        if (!loadArt(artwork,assets.resolve("assets/animation/finale/sheriff.anim")))
            throw std::runtime_error("Cannot load the finale animation. See asset_log.txt.");
        artwork.holster=assets.bitmap("assets/animation/finale/holster.png");
    }
    return artwork;
}

bool CharacterRenderer::loadArt(Art& current,const std::filesystem::path& file) {
    std::error_code ec;
    if (!std::filesystem::exists(file,ec) && !ec) return false;

    std::ifstream stream(file);
    std::string error;
    Art candidate;
    const auto reject=[&](const std::string& reason) {
        assets.log()<<"Animation "<<file.u8string()<<": "<<reason<<"\n";
        return false;
    };
    if (!stream) return reject("open failed");
    if (!candidate.library.load(stream,error)) return reject(error);
    const auto texture=[&](const std::filesystem::path& path) -> ALLEGRO_BITMAP* {
        auto loaded=assets.characterTexture(path);
        if (!loaded) return nullptr;
        candidate.textures.push_back(std::move(loaded));
        return candidate.textures.back().get();
    };
    if (const auto& hat=candidate.library.hat()) {
        candidate.hat=texture(hat->path);
        if (!candidate.hat || hat->pivot.x<0 || hat->pivot.y<0 ||
            hat->pivot.x>al_get_bitmap_width(candidate.hat) || hat->pivot.y>al_get_bitmap_height(candidate.hat))
            return reject("hat outside image");
    }
    if (const auto& weapon=candidate.library.weapon()) {
        candidate.weapon=texture(weapon->path);
        if (!candidate.weapon || weapon->pivot.x<0 || weapon->pivot.y<0 ||
            weapon->pivot.x>al_get_bitmap_width(candidate.weapon) || weapon->pivot.y>al_get_bitmap_height(candidate.weapon))
            return reject("weapon outside image");
    }
    for (std::size_t i=0;i<animation::stateCount;++i) {
        const auto& sheet=candidate.library.at(static_cast<animation::State>(i)).sheet;
        if (!sheet) continue;
        auto* bitmap=texture(sheet->path);
        if (!bitmap || !sheet->fits(al_get_bitmap_width(bitmap),al_get_bitmap_height(bitmap)))
            return reject("sheet outside image: "+sheet->path.u8string());
        candidate.sheets[i]=bitmap;
    }
    current=std::move(candidate);
    current.attempted=true;
    assets.log()<<"Animation "<<file.u8string()<<": LOADED\n";
    return true;
}

void CharacterRenderer::update(Character& actor,bool armed,
                               float dt,unsigned generation,Vec aim,bool waiting,bool victory,float blendTime) {
    constexpr bool own=true;
    const auto& art=getArt();
    auto& playback=actorPlayback;
    if (playback.generation!=generation) {
        playback.generation=generation;
        playback.animator.reset(art.library);
        playback.parts={};
        playback.wounds=0;
        playback.previous.reset();
        playback.blendFrom.reset();
    }
    const bool mirror=artMirrored(actor,own);
    using State=animation::State;
    const auto recovery=[](State state) {
        return state==State::Hit || state==State::Stagger || state==State::Kneel ||
               state==State::Fall || state==State::FallForward;
    };
    const bool leg=actor.reactionLayer.zone==HitReactionController::Zone::Low;
    const auto before=playback.animator.state();
    if (dt>0) {
        playback.animator.step(art.library,{armed,actor.ragdoll.active,actor.landed,6-actor.gun.ammo,
                              actor.marks.size(),actor.recoil,waiting,leg,
                              leg || actor.reactionLayer.balance()>.70f,victory,true,blendTime},
                              dt);
    }
    const auto state=playback.animator.state();
    actor.aiWeaponReady=state==State::Aim || state==State::Recoil ||
        (state==State::Stagger && playback.animator.elapsed()>.19f);
    if (before!=state) {
        const bool drawsFromStance=state==State::Draw &&
            (before==State::Idle || before==State::Ready);
        if ((drawsFromStance || recovery(before) || recovery(state)) && state!=State::Grounded &&
            state!=State::Recoil)
            playback.blendFrom=playback.previous;
        else playback.blendFrom.reset();
    }
    playback.blendTime=blendTime;
    auto drawing=currentSheet(art,playback,actor,own,aim);
    auto& sleeve=playback.parts.at(CharacterPart::Sleeve);
    if (art.sleeve && !actor.damageState.sleeveDetached && actor.ragdoll.active &&
        drawing.sheet && !drawing.sheet->limbs.empty() && drawing.sheet->limbs[drawing.index]) {
        const auto& limbs=*drawing.sheet->limbs[drawing.index];
        const Vec elbow=anchor(drawing,limbs[1],mirror), wrist=anchor(drawing,limbs[2],mirror);
        const Vec axis=wrist-elbow;
        sleeve.position=actor.pos+(elbow+wrist)*.5f;
        sleeve.angle=std::atan2(axis.x,-axis.y)-art.sleeveRotation*(mirror ? -1.f : 1.f);
        sleeve.hasPose=true;
        actor.damageState.sleeveDetached=true;
        const float force=std::abs(actor.bodySpeed)>1 ? std::copysign(1.f,actor.bodySpeed) : own ? -1.f : 1.f;
        playback.parts.detach(CharacterPart::Sleeve,force);
        sleeve.velocity.x+=actor.bodySpeed*.28f;
        drawing=currentSheet(art,playback,actor,own,aim);
        assets.log()<<"Sleeve detached: "<<(own ? "player" : "opponent")<<'\n';
    }
    if (art.sleeve && playback.parts.step(CharacterPart::Sleeve,dt,actor.pos.y-9.f)) {
        assets.log()<<"Sleeve landed: "<<(own ? "player" : "opponent")<<'\n';
    }
    const auto joints=landmarks(drawing);
    playback.previous=joints;
    syncHitPose(actor,drawing,mirror);
    if (actor.awaitVisualGround && !actor.visualGround && joints &&
        (state==State::Fall || state==State::FallForward) &&
        playback.animator.elapsed()>=art.library.at(state).duration*.76f) {
        const auto p=(*joints)[1];
        if (p.y>-45 || playback.animator.elapsed()>=art.library.at(state).duration*.96f) {
            actor.visualGround=actor.pos+Vec{p.x*(mirror ? -1.f : 1.f),0};
            assets.log()<<"Visual landing: "<<(own ? "player" : "opponent")<<'\n';
        }
    }
    for (const auto type : costume) {
        const bool isHat=type==CharacterPart::Hat;
        const bool isPouch=type==CharacterPart::Pouch;
        const auto& asset=isHat ? art.library.hat() : art.library.weapon();
        if (!asset || (isPouch && !pouch)) continue;
        auto& part=playback.parts.at(type);
        const bool newWound=dt>0 && playback.wounds<actor.marks.size();
        const bool detach=newWound && (isHat ? actor.marks.back().critical && damage!=DamageVisualState::Off :
            isPouch ? damage!=DamageVisualState::Off && actor.marks.size()>1 && !actor.marks.back().critical :
            !actor.alive());
        if (part.state!=PartState::Detached) {
            const auto points=attachments(drawing,type,mirror);
            if (points && !(detach && part.hasPose)) {
                const Vec axis=(*points)[1]-(*points)[0];
                const Vec base=isPouch ? Vec{0,-1} : Vec{asset->up.x*(mirror ? -1.f : 1.f),asset->up.y};
                part.position=actor.pos+(*points)[0];
                part.angle=std::atan2(axis.x,-axis.y)-std::atan2(base.x,-base.y);
                part.hasPose=true;
            }
            if (detach) {
                playback.parts.detach(type,own ? -1.f : 1.f);
                if (isPouch && part.state==PartState::Detached) assets.log()<<"Costume pouch detached\n";
            }
            else if (newWound && damage==DamageVisualState::Normal) part.state=PartState::Damaged;
        }
        playback.parts.step(type,dt,actor.pos.y-(isHat ? 5.f : 8.f));
    }
    if (dt>0 && playback.wounds<actor.marks.size()) {
        assets.log()<<"Hit reaction: "<<(own ? "player" : "opponent")<<" zone="
                    <<int(actor.reactionLayer.zone)<<" clip="<<animation::name(state)
                    <<" age="<<playback.animator.elapsed()<<'\n';
        playback.wounds=actor.marks.size();
    }
}

std::optional<std::array<Vec,2>> CharacterRenderer::attachments(const Drawing& drawing,CharacterPart type,bool mirror) {
    if (!drawing.sheet) return {};
    const auto& sheet=*drawing.sheet;
    if (type==CharacterPart::Pouch) {
        if (sheet.body.empty() || !sheet.body[drawing.index]) return {};
        const auto& body=*sheet.body[drawing.index];
        const Vec torso=body[1]-body[2];
        const Vec vertical=torso*(19.f/std::max(1.f,length(torso)));
        const Vec pos=body[2]+Vec{vertical.y,-vertical.x}*.78f+vertical*.2f;
        return std::array<Vec,2>{anchor(drawing,pos,mirror),anchor(drawing,pos+vertical,mirror)};
    }
    const auto& data=type==CharacterPart::Hat ? sheet.hat : sheet.weapon;
    if (data.empty() || !data[drawing.index]) return {};
    auto points=*data[drawing.index];
    if (drawing.blend>0 && data[drawing.adjacent])
        for (int i=0;i<2;++i)
            points[i]=points[i]+((*data[drawing.adjacent])[i]-points[i])*drawing.blend;
    for (auto& p:points) {
        p=drawing.transition.map(p);
        p={(p.x-sheet.pivotX)*sheet.scale*(mirror?-1.f:1.f),(p.y-sheet.pivotY)*sheet.scale};
        if (drawing.reaction) p=p+drawing.reaction->offset(p,drawing.fallen);
    }
    return points;
}

CharacterRenderer::Drawing CharacterRenderer::currentSheet(const Art& art,const Playback& playback,
                                                             const Character& actor,bool own,Vec target) const {
    using State=animation::State;
    const auto& player=playback.animator;
    auto state=player.state();
    const bool firing=state==State::Recoil;
    const auto* clip=&art.library.at(state);
    float time=player.elapsed();
    if (firing && art.library.sharedRecoilEdges() && clip->sheet) {
        const float edge=1/clip->sheet->fps;
        if (time<edge || time>=clip->duration-edge) {
            state=State::Aim;
            clip=&art.library.at(state);
            time=0;
        } else time-=edge;
    }
    const bool holdLast=state==State::Grounded && (!clip->sheet || player.fallState()==State::FallForward);
    if (holdLast) {
        state=player.fallState();
        clip=&art.library.at(state);
        time=clip->duration;
    }
    const auto stateIndex=static_cast<std::size_t>(state);
    const bool detached=actor.damageState.sleeveDetached && damage==DamageVisualState::Normal;
    auto* bitmap=detached && art.sleeveMask[stateIndex] ? art.sleeveMask[stateIndex] : art.sheets[stateIndex];
    if (!bitmap || !clip->sheet) return {};
    const auto& sheet=*clip->sheet;
    float view=0;
    if (sheet.views>1 && actor.bakedAim) {
        const auto& grid=*actor.bakedAim;
        const float aim=grid.sample(actor.pos,firing ? actor.aim : target,artMirrored(actor,own));
        const float pitch=grid.minimum+aim*grid.spacing;
        view=std::clamp((pitch-sheet.minimumPitch)/sheet.pitchSpacing,0.f,float(sheet.views-1));
    }
    const int nearest=int(std::lround(view));
    const auto frame=sheet.frame(holdLast ? float(sheet.frames)/sheet.fps : time,
                                 !holdLast && clip->loop,nearest);
    const int index=(frame.y-sheet.cell.y)/sheet.cell.height*sheet.columns+(frame.x-sheet.cell.x)/sheet.cell.width;
    const int adjacent=index+(view<nearest ? -sheet.framesPerView : sheet.framesPerView);
    const float blend=std::abs(view-nearest);
    Drawing result;
    result.bitmap=bitmap;
    result.sheet=&sheet;
    result.frame=frame;
    result.index=result.adjacent=index;
    result.reaction=actor.reactionLayer.active() ? &actor.reactionLayer : nullptr;
    result.fallen=state==State::Grounded ||
        ((state==State::Fall || state==State::FallForward) && player.elapsed()>.42f);
    if (!actor.ragdoll.active && actor.stepAge<.3f)
        result.footLock=std::clamp(actor.stepStart-actor.pos.x,-19.f,19.f)*
                        (1-smooth01((actor.stepAge-.055f)/.245f));
    if (blend>.0001f && adjacent>=0 && adjacent<sheet.frames && !sheet.limbs.empty() &&
        sheet.limbs[index] && sheet.limbs[adjacent]) {
        result.adjacent=adjacent;
        result.blend=blend;
        result.warp.active=true;
        for (int i=0;i<3;++i) {
            const auto p=(*sheet.limbs[index])[3+i];
            result.warp.source[i]=p;
            result.warp.delta[i]=((*sheet.limbs[adjacent])[3+i]-p)*blend;
        }
    }
    if (playback.blendFrom && player.transitionElapsed()<playback.blendTime) {
        if (const auto points=landmarks(result)) {
            result.transition.active=true;
            result.transition.count=points->size();
            const float t=1-smooth01(player.transitionElapsed()/playback.blendTime);
            for (std::size_t i=0;i<points->size();++i) {
                const Vec old=(*playback.blendFrom)[i];
                const Vec p=(*points)[i];
                result.transition.source[i]=p*(1/sheet.scale)+Vec{sheet.pivotX,sheet.pivotY};
                const Vec delta=(old-p)*(t/sheet.scale);
                result.transition.delta[i]=delta*std::min(1.f,55.f/std::max(1.f,length(delta)));
            }
        }
    }
    return result;
}

std::optional<std::array<Vec,6>> CharacterRenderer::landmarks(const Drawing& drawing) {
    const auto* sheet=drawing.sheet;
    const auto i=drawing.index;
    if (!sheet || sheet->body.empty() || sheet->limbs.empty() || !sheet->body[i] || !sheet->limbs[i]) return {};
    const auto& body=*sheet->body[i];
    std::array<Vec,6> points{body[0],body[1],body[2],body[3],body[4],(*sheet->limbs[i])[5]};
    for (auto& p:points)
        p=(drawing.transition.map(drawing.warp.map(p))-Vec{sheet->pivotX,sheet->pivotY})*sheet->scale;
    return points;
}

Vec CharacterRenderer::anchor(const Drawing& drawing,Vec point,bool mirror) {
    const auto& sheet=*drawing.sheet;
    point=drawing.transition.map(drawing.warp.map(point));
    Vec p{(point.x-sheet.pivotX)*sheet.scale*(mirror?-1.f:1.f),(point.y-sheet.pivotY)*sheet.scale};
    p.x+=drawing.footLock*(1-smooth01(-p.y/49.f));
    return drawing.reaction ? p+drawing.reaction->offset(p,drawing.fallen) : p;
}

void CharacterRenderer::syncHitPose(Character& actor,const Drawing& drawing,bool mirror) {
    const auto* sheet=drawing.sheet;
    const auto i=drawing.index;
    if (!sheet || sheet->limbs.empty() || sheet->body.empty() || !sheet->limbs[i] || !sheet->body[i]) {
        actor.hitPose.reset();
        return;
    }
    const auto& joints=*sheet->body[i];
    const auto& limbs=*sheet->limbs[i];
    const auto point=[&](Vec p) { return anchor(drawing,p,mirror); };
    const Vec neck=point(joints[0]), chest=point(joints[1]), pelvis=point(joints[2]);
    const Vec rise=neck-chest;
    const Vec top=neck+rise*(16.f/std::max(1.f,length(rise)));
    const Vec broad=chest+(neck-chest)*.18f;
    auto& segments=actor.hitPose.emplace().segments;
    segments[0]={top,neck,14.f,true};
    segments[1]={broad,pelvis,20.f};
    segments[2]={pelvis,pelvis,18.f};
    segments[CharacterHitPose::Neck]={broad,neck,10.f};
    for (int chain=0;chain<4;++chain) {
        const int src=chain*3, dest=chain*2+3;
        segments[dest]={point(limbs[src]),point(limbs[src+1]),chain<2 ? 9.f : 13.f};
        segments[dest+1]={point(limbs[src+1]),point(limbs[src+2]),chain<2 ? 8.f : 10.f};
    }
    if (actor.damageState.sleeveDetached && damage==DamageVisualState::Normal)
        segments[4].radius=0;
}

void CharacterRenderer::cycleDamage() {
    damage=static_cast<DamageVisualState>((int(damage)+1)%3);
    assets.log()<<"Damage effects: "<<(damage==DamageVisualState::Normal ? "Normal" :
                  damage==DamageVisualState::Reduced ? "Reduced" : "Off")<<'\n';
}

void CharacterRenderer::drawHitPose(const Character& actor) {
    if (!actor.hitPose) return;
    for (const auto& segment:actor.hitPose->segments) {
        if (segment.radius<=0) continue;
        const Vec a=actor.pos+segment.a,b=actor.pos+segment.b;
        const auto tint=segment.critical ? al_premul_rgba(163,82,43,100) : al_premul_rgba(36,132,133,90);
        renderPrimitives::line(a.x,a.y,b.x,b.y,tint,segment.radius*2);
        renderPrimitives::filled_circle(a.x,a.y,segment.radius,tint);
        if (length(b-a)>1) renderPrimitives::filled_circle(b.x,b.y,segment.radius,tint);
    }
}

void CharacterRenderer::drawSheet(const Drawing& drawing,Vec pivot,bool mirror) {
    const auto& sheet=*drawing.sheet;
    const auto cell=drawing.frame;
    if (drawing.warp.active || drawing.transition.active || drawing.reaction || drawing.footLock!=0) {
        constexpr int columns=20, rows=22;
        constexpr int stride=columns+1;
        std::array<ALLEGRO_VERTEX,stride*(rows+1)> vertices;
        for (int y=0;y<=rows;++y) for (int x=0;x<=columns;++x) {
            const Vec p{float(x)*cell.width/columns,float(y)*cell.height/rows};
            const Vec screen=pivot+anchor(drawing,p,mirror);
            auto& v=vertices[y*stride+x];
            v={screen.x,screen.y,0,
               cell.x+std::clamp(p.x,.5f,cell.width-.5f),cell.y+std::clamp(p.y,.5f,cell.height-.5f),
               al_map_rgb(255,255,255)};
        }
        static const auto indices=[] {
            std::array<int,columns*rows*6> result{};
            int position=0;
            for (int y=0;y<rows;++y) for (int x=0;x<columns;++x) {
                const int a=y*stride+x;
                for (int i : {a,a+stride,a+1,a+1,a+stride,a+stride+1}) result[position++]=i;
            }
            return result;
        }();
        renderPrimitives::indexed_prim(vertices.data(),nullptr,drawing.bitmap,indices.data(),int(indices.size()),ALLEGRO_PRIM_TRIANGLE_LIST);
        return;
    }
    const float xOffset=mirror ? cell.width-sheet.pivotX : sheet.pivotX;
    al_draw_scaled_bitmap(drawing.bitmap,cell.x,cell.y,cell.width,cell.height,
                          pivot.x-xOffset*sheet.scale,pivot.y-sheet.pivotY*sheet.scale,
                          cell.width*sheet.scale,cell.height*sheet.scale,
                          mirror ? ALLEGRO_FLIP_HORIZONTAL : 0);
}

void CharacterRenderer::draw(const Character& actor,Vec aim) {
    constexpr bool own=true;
    const auto& art=getArt();
    const auto& playback=actorPlayback;
    const auto sheet=currentSheet(art,playback,actor,own,aim);
    if (sheet.bitmap && sheet.sheet->composition==animation::Composition::Full) {
        const bool mirror=artMirrored(actor,own);
        const auto& atlas=*sheet.sheet;
        const int frame=sheet.index;
        Vec shade=actor.pos;
        if (actor.ragdoll.active && !atlas.body.empty() && atlas.body[frame])
            shade.x+=anchor(sheet,(*atlas.body[frame])[2],mirror).x*.55f;
        drawShadow(shade.x,shade.y,actor.ragdoll.active ? 62.f : 40.f);
        if (!atlas.limbs.empty() && atlas.limbs[frame]) {
            const auto& legs=*atlas.limbs[frame];
            for (int index : {8,11}) {
                const Vec foot=anchor(sheet,legs[index],mirror);
                if (foot.y>-18)
                    renderPrimitives::filled_ellipse(actor.pos.x+foot.x,actor.pos.y,15,2.6f,
                                           combatEffects::tint(39,25,11,.34f));
            }
        }
        drawSheet(sheet,actor.pos,mirror);
        if (art.holster && !atlas.body.empty() && atlas.body[frame]) {
            const auto& body=*atlas.body[frame];
            const Vec hip=body[2], trunk=body[1]-hip;
            const Vec waist=hip+Vec{-trunk.y,trunk.x}*.22f+trunk*.11f;
            const Vec base=anchor(sheet,waist,mirror), up=anchor(sheet,waist+trunk*.3f,mirror)-base;
            const Vec pivot{al_get_bitmap_width(art.holster)*.5f,al_get_bitmap_height(art.holster)*.5f};
            CharacterDamageRenderer::draw(art.holster,pivot,actor.pos+base,atlas.scale,
                                           std::atan2(up.x,-up.y)+.14f*(mirror ? -1.f : 1.f),mirror);
        }
        const auto& sleeve=playback.parts.at(CharacterPart::Sleeve);
        if (art.sleeve && sleeve.state==PartState::Detached && damage==DamageVisualState::Normal) {
            drawShadow(sleeve.position.x,actor.pos.y,19.f);
            const Vec pivot{al_get_bitmap_width(art.sleeve)*.5f,al_get_bitmap_height(art.sleeve)*.5f};
            CharacterDamageRenderer::draw(art.sleeve,pivot,sleeve.position,atlas.scale,sleeve.angle,mirror);
        }
        for (const auto type : costume) {
            const bool isHat=type==CharacterPart::Hat;
            const bool isPouch=type==CharacterPart::Pouch;
            auto* bitmap=isHat ? art.hat : isPouch ? (art.weapon ? pouch : nullptr) : art.weapon;
            if (!bitmap) continue;
            const auto& part=playback.parts.at(type);
            const auto& asset=*(isHat ? art.library.hat() : art.library.weapon());
            const Vec pivot=isPouch ? Vec{al_get_bitmap_width(bitmap)*.5f,al_get_bitmap_height(bitmap)*.5f} : asset.pivot;
            const float defaultScale=atlas.scale*(isPouch ? .84f : 1.f);
            if (part.state==PartState::Detached) {
                if (type==CharacterPart::Weapon || damage!=DamageVisualState::Off) {
                    drawShadow(part.position.x,actor.pos.y,13.f);
                    CharacterDamageRenderer::draw(bitmap,pivot,part.position,defaultScale,part.angle,mirror);
                }
            } else if (const auto points=attachments(sheet,type,mirror); points && part.state!=PartState::Hidden) {
                const Vec axis=(*points)[1]-(*points)[0];
                const float rest=isPouch ? 0.f : std::atan2(asset.up.x*(mirror?-1.f:1.f),-asset.up.y);
                const float scale=type==CharacterPart::Weapon ? length(axis)/length(asset.up) : defaultScale;
                CharacterDamageRenderer::draw(bitmap,pivot,actor.pos+(*points)[0],scale,
                                              std::atan2(axis.x,-axis.y)-rest,mirror,
                                              isHat && damage==DamageVisualState::Normal && part.state==PartState::Damaged);
            }
        }
        if (damage!=DamageVisualState::Off && !atlas.body.empty() && atlas.body[frame]) {
            const auto& joints=*atlas.body[frame];
            const std::array<float,5> height{-96.f,-65.f,6.f,62.f,112.f};
            for (const auto& mark:actor.marks) {
                if (damage==DamageVisualState::Reduced && !mark.critical) continue;
                if (mark.attachment && actor.hitPose) {
                    if (const auto point=actor.hitPose->place(*mark.attachment))
                        combatEffects::clothMark(actor.pos+*point,mark);
                    continue;
                }
                const auto upper=std::upper_bound(height.begin()+1,height.end()-1,mark.pos.y);
                const auto i=static_cast<std::size_t>(upper-height.begin()-1);
                const float t=std::clamp((mark.pos.y-height[i])/(height[i+1]-height[i]),0.f,1.f);
                const auto axis=joints[i+1]-joints[i];
                const float width=std::min(9.f,std::abs(mark.pos.x)*.30f);
                const auto side=Vec{axis.y,-axis.x}*(std::copysign(width,mark.pos.x)/
                                                     std::max(1.f,length(axis))* (1.f/atlas.scale));
                const auto point=joints[i]+axis*t+side;
                combatEffects::clothMark(actor.pos+anchor(sheet,point,mirror),mark);
            }
        }
        return;
    }

}

void CharacterRenderer::drawShadow(float x, float y, float width) {
    using combatEffects::tint;
    renderPrimitives::filled_ellipse(x+5, y+1, width+5, 8, tint(44, 32, 23, .13f));
    renderPrimitives::filled_ellipse(x+3, y, width, 5.6f, tint(42, 29, 21, .26f));
    renderPrimitives::filled_ellipse(x, y-1.1f, width*.72f, 3.3f, tint(30, 21, 15, .30f));
 }

