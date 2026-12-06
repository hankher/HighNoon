#include "CharacterAnimation.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <utility>

namespace animation {
namespace {
constexpr std::array<const char*,stateCount> states{
    "ready","draw","aim","recoil","hit","fall","grounded","idle","stagger","kneel","fall_forward","victory"
};
constexpr std::array<const char*,layerCount> layers{"body","upper_arm","forearm"};

Pose interpolate(Pose from, Pose to, float t) {
    const auto mix=[t](float a,float b) { return a+(b-a)*t; };
    return {mix(from.extension,to.extension),mix(from.kick,to.kick),
            mix(from.lift,to.lift),mix(from.collapse,to.collapse)};
}
float smooth(float t) {
    t=std::clamp(t,0.f,1.f);
    return t*t*(3.f-2.f*t);
}
bool readPath(std::istringstream& row, std::filesystem::path& path) {
    std::string value;
    if (!(row>>std::quoted(value)) || value.empty()) return false;
    path=std::filesystem::u8path(value);
    if (path.is_absolute() || path.has_root_name() || path.has_root_directory()) return false;
    for(const auto& component:path) if (component=="..") return false;
    return path.begin()!=path.end() && *path.begin()=="assets" && path.has_extension();
}
bool validRegion(const Region& r) {
    return r.x>=0 && r.y>=0 && r.width>0 && r.height>0 &&
           r.x<=32768 && r.y<=32768 && r.width<=32768 && r.height<=32768;
}
bool unit(float value) { return std::isfinite(value) && value>=0 && value<=1; }
bool ended(std::istringstream& row) {
    row>>std::ws;
    return row.eof();
}
bool readPoint(std::istringstream& row,Vec& p) {
    return bool(row>>p.x>>p.y) && std::isfinite(p.x) && std::isfinite(p.y) &&
           std::abs(p.x)<32768 && std::abs(p.y)<32768;
}
template<std::size_t Count>
bool readMarkers(std::istringstream& row,int frames,std::vector<std::optional<std::array<Vec,Count>>>& list) {
    int index;
    std::array<Vec,Count> points;
    if (!(row>>index) || index<0 || index>=frames) return false;
    if (list.empty()) list.resize(frames);
    if (list[index]) return false;
    for (auto& point:points) if (!readPoint(row,point)) return false;
    if (!ended(row)) return false;
    list[index]=points;
    return true;
}
}

const char* name(State state) { return states[static_cast<std::size_t>(state)]; }

bool Region::fits(int bitmapWidth,int bitmapHeight) const {
    return validRegion(*this) && x+width<=bitmapWidth && y+height<=bitmapHeight;
}

Region Sheet::frame(float elapsed,bool loop,int view) const {
    const int count=framesPerView ? framesPerView : frames;
    const float tick=std::max(0.f,elapsed)*fps;
    const int inner=loop ? static_cast<int>(std::fmod(tick,float(count)))
                         : static_cast<int>(std::min(tick,float(count-1)));
    const int index=std::clamp(view,0,views-1)*count+inner;
    return {cell.x+(index%columns)*cell.width,cell.y+(index/columns)*cell.height,
            cell.width,cell.height};
}

std::optional<BakedAim> Sheet::shotGrid() const {
    if (views<2 || !framesPerView || muzzle.size()!=static_cast<std::size_t>(frames)) return {};
    BakedAim result{minimumPitch,pitchSpacing,{}};
    for (int i=0;i<views;++i) {
        if (!muzzle[i*framesPerView]) return {};
        const Vec p=*muzzle[i*framesPerView];
        result.muzzle.push_back({(p.x-pivotX)*scale,(p.y-pivotY)*scale});
    }
    return result;
}

bool Sheet::fits(int bitmapWidth,int bitmapHeight) const {
    if (!cell.fits(bitmapWidth,bitmapHeight)) return false;
    const auto occupiedColumns=std::min(columns,frames);
    const auto rows=1+(frames-1)/columns;
    return cell.x+static_cast<long long>(occupiedColumns)*cell.width<=bitmapWidth &&
           cell.y+static_cast<long long>(rows)*cell.height<=bitmapHeight;
}

Pose Clip::pose(float elapsed) const {
    if (keys.empty()) return {};
    const float time=loop ? std::fmod(std::max(0.f,elapsed),duration) : std::max(0.f,elapsed);
    const auto next=std::upper_bound(keys.begin(),keys.end(),time,[](float t,const Key& k) {
        return t<k.time;
    });
    if (next==keys.begin()) return next->pose;
    if (next==keys.end()) return keys.back().pose;
    const auto& before=*(next-1);
    return interpolate(before.pose,next->pose,(time-before.time)/(next->time-before.time));
}

Library::Library() {
    clips[0]={1.8f,true,{{0,{0,0,0,0}},{.9f,{0,0,-.7f,0}},{1.8f,{0,0,0,0}}},{}};
    clips[1]={.24f,false,{{0,{0,0,0,0}},{.10f,{.42f,0,0,0}},{.24f,{1,0,0,0}}},{}};
    clips[2]={1.f,true,{{0,{1,0,0,0}}},{}};
    clips[3]={.18f,false,{{0,{1,1,0,0}},{.055f,{1,.53f,0,0}},{.18f,{1,0,0,0}}},{}};
    clips[4]={.24f,false,{{0,{1,0,0,0}},{.055f,{1,0,1.1f,0}},{.24f,{1,0,0,0}}},{}};
    clips[5]={.63f,false,{{0,{0,0,0,0}},{.09f,{0,0,0,.28f}},{.2f,{0,0,0,1}}},{}};
    clips[6]={1.f,false,{{0,{0,0,0,1}}},{}};
    clips[7]=clips[0];
    clips[8]=clips[4];
    clips[9]=clips[4];
    clips[10]=clips[5];
    clips[11]=clips[2];
}

bool Library::load(std::istream& manifest,std::string& error) {
    Library candidate=*this;
    bool header=false;
    int active=-1;
    std::array<bool,stateCount> seen{};
    std::array<bool,layerCount> partSeen{};
    bool rigSeen=false;
    int lineNumber=0;
    std::string line;
    const auto failure=[&](const char* reason) {
        error="line "+std::to_string(lineNumber)+": "+reason;
        return false;
    };

    while(std::getline(manifest,line)) {
        ++lineNumber;
        std::istringstream row(line);
        std::string command;
        if (!(row>>command) || command.front()=='#') continue;
        if (!header) {
            int version=0;
            if (command!="animation" || !(row>>version) || version!=1 || !ended(row))
                return failure("expected animation 1");
            header=true;
            continue;
        }
        if (active<0 && command=="clip") {
            std::string state, playback;
            float duration;
            if (!(row>>state>>duration>>playback) || !ended(row) ||
                !std::isfinite(duration) || duration<=0 || duration>60 ||
                (playback!="loop" && playback!="once")) return failure("invalid clip");
            const auto found=std::find(states.begin(),states.end(),state);
            if (found==states.end()) return failure("unknown state");
            active=static_cast<int>(found-states.begin());
            if (seen[active]) return failure("duplicate clip");
            seen[active]=true;
            candidate.clips[active]={duration,playback=="loop",{},{}};
        } else if (active<0 && command=="part") {
            std::string layer;
            Part part;
            if (!(row>>layer) || !readPath(row,part.path) ||
                !(row>>part.source.x>>part.source.y>>part.source.width>>part.source.height) ||
                !validRegion(part.source) || !ended(row)) return failure("invalid part");
            const auto found=std::find(layers.begin(),layers.end(),layer);
            if (found==layers.end()) return failure("unknown layer");
            const auto index=static_cast<std::size_t>(found-layers.begin());
            if (partSeen[index]) return failure("duplicate part");
            partSeen[index]=true;
            candidate.parts[index]=std::move(part);
        } else if (active<0 && (command=="hat" || command=="weapon")) {
            HatAsset part;
            auto& asset=command=="hat" ? candidate.hatAsset : candidate.weaponAsset;
            if (asset || !readPath(row,part.path) || !readPoint(row,part.pivot) ||
                !readPoint(row,part.up) || length(part.up)<1 || !ended(row))
                return failure("invalid attachment asset");
            asset=std::move(part);
        } else if (active<0 && command=="continuous_aim" && ended(row)) {
            candidate.interpolateAim=true;
        } else if (active<0 && command=="recoil_aim_edges" && ended(row)) {
            candidate.reuseAimForRecoil=true;
        } else if (active<0 && command=="rig") {
            AimRig rig;
            const auto joint=[](Vec p) {
                return std::isfinite(p.x) && std::isfinite(p.y) && std::abs(p.x)<=90 && std::abs(p.y)<=120;
            };
            if (rigSeen || !(row>>rig.shoulder.x>>rig.shoulder.y>>rig.elbow.x>>rig.elbow.y>>
                                  rig.grip.x>>rig.grip.y) || !ended(row) ||
                !joint(rig.shoulder) || !joint(rig.elbow) || !joint(rig.grip) ||
                length(rig.elbow-rig.shoulder)<1 || length(rig.grip-rig.elbow)<1)
                return failure("invalid rig anchors");
            candidate.aimRig=rig;
            rigSeen=true;
        } else if (active>=0 && command=="key") {
            auto& clip=candidate.clips[active];
            Key key{};
            if (!(row>>key.time>>key.pose.extension>>key.pose.kick>>key.pose.lift>>key.pose.collapse) ||
                !ended(row) || !std::isfinite(key.time) || key.time<0 || key.time>clip.duration ||
                (!clip.keys.empty() && key.time<=clip.keys.back().time) ||
                !unit(key.pose.extension) || !unit(key.pose.kick) || !unit(key.pose.collapse) ||
                !std::isfinite(key.pose.lift) || std::abs(key.pose.lift)>20) return failure("invalid key");
            clip.keys.push_back(key);
        } else if (active>=0 && command=="sheet") {
            auto& clip=candidate.clips[active];
            Sheet sheet;
            std::string composition;
            if (clip.sheet || !(row>>composition) || !readPath(row,sheet.path) ||
                !(row>>sheet.cell.x>>sheet.cell.y>>sheet.cell.width>>sheet.cell.height>>
                       sheet.columns>>sheet.frames>>sheet.fps>>sheet.pivotX>>sheet.pivotY>>sheet.scale) ||
                !ended(row) || !validRegion(sheet.cell) || sheet.columns<1 || sheet.columns>4096 ||
                sheet.frames<1 || sheet.frames>4096 || !std::isfinite(sheet.fps) || sheet.fps<=0 || sheet.fps>240 ||
                !std::isfinite(sheet.pivotX) || sheet.pivotX<0 || sheet.pivotX>sheet.cell.width ||
                !std::isfinite(sheet.pivotY) || sheet.pivotY<0 || sheet.pivotY>sheet.cell.height ||
                !std::isfinite(sheet.scale) || sheet.scale<.01f || sheet.scale>8)
                return failure("invalid sheet");
            if (composition=="body") sheet.composition=Composition::BodyOnly;
            else if (composition!="full") return failure("invalid composition");
            if ((active==int(State::Fall) || active==int(State::FallForward) || active==int(State::Grounded)) &&
                sheet.composition==Composition::BodyOnly) return failure("falling clip needs a full sheet");
            if ((active==int(State::Ready) || active==int(State::Idle)) && sheet.composition==Composition::BodyOnly)
                return failure("ready clip needs a full sheet");
            clip.sheet=std::move(sheet);
        } else if (active>=0 && command=="angles") {
            auto& sheet=candidate.clips[active].sheet;
            if (!sheet || sheet->composition!=Composition::Full || sheet->framesPerView ||
                (active!=int(State::Aim) && active!=int(State::Recoil)) ||
                !(row>>sheet->views>>sheet->framesPerView>>sheet->minimumPitch>>sheet->pitchSpacing) ||
                !ended(row) || sheet->views<2 || sheet->views>181 || sheet->framesPerView<1 ||
                sheet->framesPerView>sheet->frames || sheet->views*sheet->framesPerView!=sheet->frames ||
                !std::isfinite(sheet->minimumPitch) || !std::isfinite(sheet->pitchSpacing) ||
                sheet->pitchSpacing<=0 || sheet->minimumPitch < -89 ||
                sheet->minimumPitch+(sheet->views-1)*sheet->pitchSpacing > 89)
                return failure("invalid directional sheet");
            sheet->muzzle.resize(sheet->frames);
        } else if (active>=0 && command=="muzzle") {
            auto& sheet=candidate.clips[active].sheet;
            int index;
            Vec point;
            if (!sheet || sheet->muzzle.empty() || !(row>>index>>point.x>>point.y) ||
                !ended(row) || index<0 || index>=sheet->frames || sheet->muzzle[index] ||
                !std::isfinite(point.x) || !std::isfinite(point.y) ||
                point.x<0 || point.y<0 || point.x>sheet->cell.width || point.y>sheet->cell.height)
                return failure("invalid muzzle marker");
            sheet->muzzle[index]=point;
        } else if (active>=0 && command=="body") {
            auto& sheet=candidate.clips[active].sheet;
            int index;
            Sheet::Body points;
            if (!sheet || !(row>>index) || index<0 || index>=sheet->frames)
                return failure("invalid body marker index");
            if (sheet->body.empty()) sheet->body.resize(sheet->frames);
            if (sheet->body[index]) return failure("duplicate body marker");
            for (auto& point:points) {
                if (!(row>>point.x>>point.y) || !std::isfinite(point.x) || !std::isfinite(point.y) ||
                    point.x<0 || point.x>sheet->cell.width || point.y<0 || point.y>sheet->cell.height)
                    return failure("invalid body marker");
            }
            if (!ended(row)) return failure("unexpected body marker data");
            sheet->body[index]=points;
        } else if (active>=0 && command=="limbs") {
            auto& sheet=candidate.clips[active].sheet;
            if (!sheet || !readMarkers(row,sheet->frames,sheet->limbs)) return failure("invalid limb projection");
        } else if (active>=0 && command=="hat_pose") {
            auto& sheet=candidate.clips[active].sheet;
            if (!sheet || !readMarkers(row,sheet->frames,sheet->hat)) return failure("invalid hat projection");
        } else if (active>=0 && command=="weapon_pose") {
            auto& sheet=candidate.clips[active].sheet;
            if (!sheet || !readMarkers(row,sheet->frames,sheet->weapon)) return failure("invalid weapon projection");
        } else if (active>=0 && command=="end" && ended(row)) {
            auto& clip=candidate.clips[active];
            if (clip.sheet && clip.sheet->composition==Composition::Full &&
                (active==int(State::Aim) || active==int(State::Recoil)) && !clip.sheet->shotGrid())
                return failure("full aiming clip needs directional muzzle markers");
            if (clip.keys.empty()) {
                clip.keys=this->clips[active].keys;
                const float oldDuration=this->clips[active].duration;
                for(auto& key:clip.keys) key.time*=clip.duration/oldDuration;
            }
            active=-1;
        } else return failure("unexpected entry");
    }
    if (!header || active>=0) return failure("incomplete manifest");
    *this=std::move(candidate);
    error.clear();
    return true;
}

void Animator::reset(const Library& library) {
    *this=Animator{};
    current=library.at(State::Ready).pose(0);
}

void Animator::transition(State next) {
    startPose=current;
    active=next;
    age=blendAge=0;
}

// 依操作和角色狀態選擇終局的 2D 動畫，片段時間用於維持拔槍與勝利動作的順序。
void Animator::step(const Library& library,const Signals& input,float dt) {
    dt=std::max(0.f,dt);
    age+=dt;
    blendAge+=dt;
    const bool fired=input.fired>lastFired;
    const bool wounded=input.wounds>lastWounds;
    lastFired=input.fired;
    lastWounds=input.wounds;
    auto next=active;
    bool resume=false;
    const auto impact=[](State state) {return state==State::Hit || state==State::Stagger || state==State::Kneel;};
    if (input.falling || input.grounded) {
        resumeImpact.reset();
        if (active!=State::Fall && active!=State::FallForward && active!=State::Grounded) {
            fall=input.fallForward && library.at(State::FallForward).sheet ? State::FallForward : State::Fall;
            next=fall;
        } else if (active!=State::Grounded && input.grounded && age>=library.at(active).duration)
            next=State::Grounded;
    } else if (!input.armed)
        next=input.waiting && library.at(State::Idle).sheet ? State::Idle : State::Ready;
    else if (fired) {
        if (input.preserveHit && impact(active)) {
            resumeImpact=active;
            resumeAge=age;
        }
        next=State::Recoil;
    }
    else if (active==State::Recoil && resumeImpact && (wounded || age>=library.at(active).duration)) {
        next=*resumeImpact;
        resume=true;
    }
    else if (wounded && !(input.preserveHit &&
             (active==State::Hit || active==State::Stagger || active==State::Kneel)))
        next=input.woundedLeg && library.at(State::Kneel).sheet ? State::Kneel : State::Hit;
    else if (active==State::Ready || active==State::Idle) next=State::Draw;
    else if (active==State::Hit && age>=library.at(active).duration && library.at(State::Stagger).sheet)
        next=State::Stagger;
    else if (active!=State::Victory &&
             (active==State::Aim || active==State::Fall || active==State::FallForward ||
              active==State::Grounded || age>=library.at(active).duration))
        next=input.victorious && library.at(State::Victory).sheet ? State::Victory : State::Aim;

    if (next!=active || (next==State::Hit && wounded && !input.preserveHit) || (next==State::Recoil && fired))
        transition(next);
    if (resume) {
        age=std::min(resumeAge,library.at(active).duration);
        resumeImpact.reset();
    }
    auto target=library.at(active).pose(age);
    if (active==State::Recoil || active==State::Hit) target.extension=1.f;
    const float blendDuration=active==State::Recoil ? .025f : input.blendTime;
    current=interpolate(startPose,target,smooth(blendAge/blendDuration));
    if (active==State::Recoil) {
        current.extension=1.f;
        current.kick=std::max(current.kick,input.recoil*input.recoil);
    }
    if (active==State::Hit) current.extension=1.f;
}
}
