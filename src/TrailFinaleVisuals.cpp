#include "RenderPrimitives.h"
#include "GameRenderer.h"

#include "CombatEffects.h"
#include <cstdio>
#include <initializer_list>

namespace {
using combatEffects::tint;
constexpr float pi=3.14159265f;
constexpr float road=554.f;
constexpr float hitch=492.f;
constexpr float mark=TrailFinale::standingHip.x;
ALLEGRO_COLOR rgb(int r,int g,int b) { return al_map_rgb(r,g,b); }
float ease(float t) { return smooth01(t); }
float lerp(float a,float b,float t) { return a+(b-a)*t; }
Vec lerp(Vec a,Vec b,float t) { return a+(b-a)*t; }

void line(Vec a,Vec b,ALLEGRO_COLOR color,float width) {
    renderPrimitives::line(a.x,a.y,b.x,b.y,color,width);
}

void contour(Vec anchor,std::initializer_list<Vec> points,ALLEGRO_COLOR color) {
    std::array<float,40> vertices{};
    unsigned count=0;
    float area=0;
    Vec previous=*(points.end()-1);
    for (const auto point:points) {
        area+=previous.x*point.y-previous.y*point.x;
        previous=point;
        vertices[count++]=point.x+anchor.x;
        vertices[count++]=point.y+anchor.y;
    }
    if (area>0) {
        for (unsigned a=0,b=count-2;a<b;a+=2,b-=2) {
            std::swap(vertices[a],vertices[b]);
            std::swap(vertices[a+1],vertices[b+1]);
        }
    }
    renderPrimitives::filled_polygon(vertices.data(),count/2,color);
}

void taper(Vec a,Vec b,float first,float last,ALLEGRO_COLOR color) {
    const Vec axis=b-a;
    const Vec normal=Vec{-axis.y,axis.x}*(.5f/std::max(1.f,length(axis)));
    contour({}, {a+normal*first,b+normal*last,b-normal*last,a-normal*first},color);
}

struct Horse {
    float x, gait, activity, bob;
    Vec seat() const { return {x-12,road-121+bob}; }
};

void drawHorse(const Horse& horse) {
    const Vec ground{horse.x,road};
    const Vec body=ground+Vec{0,horse.bob};
    const auto deep=rgb(36,24,19);
    const auto dark=rgb(58,34,24);
    const auto coat=rgb(93,52,34);
    const auto copper=rgb(157,96,58);
    const auto tack=rgb(50,29,25);
    renderPrimitives::filled_ellipse(ground.x+9,road+2,116,12,tint(22,14,11,.49f));

    const auto leg=[&](bool front,bool near) {
        const float phase=horse.gait+(near ? 0.f : pi)+(front ? .85f : -.85f);
        const float stride=std::sin(phase)*22*horse.activity;
        const float lift=std::max(0.f,std::cos(phase))*20*horse.activity;
        const float x=front ? 65.f : -60.f;
        const float depth=near ? 0.f : 11.f;
        const Vec root=body+Vec{x+depth,-89};
        const Vec knee=body+Vec{x+(front ? 4.f : -13.f)+stride*.48f+depth,-49-lift*.31f};
        const Vec hoof=ground+Vec{x+stride+depth,-3-lift};
        const auto color=near ? dark : deep;
        taper(root,knee,front ? 19.f : 28.f,12,color);
        taper(knee,hoof,12,9,color);
        contour(hoof,{{-6,-10},{5,-10},{11,-1},{10,3},{-7,3}},deep);
        if (near) line(knee+Vec{4,0},hoof+Vec{4,-6},copper,1);
    };
    leg(false,false);
    leg(true,false);

    const float tail=std::sin(horse.gait*.6f)*7.f*horse.activity;
    contour(body,{{-87,-111},{-99,-105},{-109,-77+tail},{-121,-56+tail},
                   {-110,-57+tail},{-99,-68+tail},{-86,-95}},deep);
    contour(body,{{-90,-97},{-87,-121},{-62,-137},{-27,-132},{20,-129},{55,-138},
                   {77,-128},{82,-100},{71,-82},{44,-73},{-26,-73},{-67,-80}},coat);
    renderPrimitives::filled_ellipse(body.x-49,body.y-100,31,24,dark);
    line(body+Vec{-77,-123},body+Vec{-59,-135},copper,1.5f);
    line(body+Vec{-55,-134},body+Vec{-24,-131},copper,1.5f);
    leg(false,true);
    leg(true,true);

    const float nod=std::sin(horse.gait)*4.f*horse.activity;
    contour(body,{{41,-113},{65,-141},{71,-173+nod},{84,-179+nod},{100,-159},
                   {88,-123},{78,-87},{55,-82}},coat);
    contour(body,{{57,-129},{65,-154},{71,-177+nod},{79,-182+nod},{86,-170+nod},{76,-147},{67,-123}},deep);
    contour(body,{{75,-166+nod},{73,-189+nod},{82,-188+nod},{89,-173+nod}},dark);
    contour(body,{{86,-171+nod},{94,-192+nod},{100,-190+nod},{99,-167+nod}},coat);
    contour(body,{{83,-172+nod},{100,-173+nod},{120,-157+nod},{132,-144+nod},{128,-134+nod},
                   {115,-134+nod},{96,-144+nod},{86,-146+nod}},coat);
    contour(body,{{117,-151+nod},{130,-147+nod},{133,-141+nod},{128,-134+nod},{117,-136+nod}},dark);
    renderPrimitives::filled_circle(body.x+101,body.y-160+nod,2.4f,deep);
    renderPrimitives::filled_circle(body.x+102,body.y-160+nod,.75f,copper);
    line(body+Vec{98,-169+nod},body+Vec{113,-153+nod},tack,3.f);
    line(body+Vec{113,-153+nod},body+Vec{118,-139+nod},tack,2.f);
    line(body+Vec{116,-142+nod},body+Vec{54,-113},deep,1.65f);

    contour(body,{{-42,-131},{15,-131},{24,-110},{20,-99},{-35,-104}},rgb(117,62,36));
    line(body+Vec{-38,-109},body+Vec{16,-104},copper,2.f);
    contour(body,{{-33,-135},{-16,-137},{-3,-132},{12,-133},{18,-126},{13,-120},{-33,-122}},tack);
    line(body+Vec{-4,-124},body+Vec{-1,-99},tack,3.f);
    renderPrimitives::ellipse(body.x,body.y-97,5,4,copper,1.4f);
}

void sheriff(Vec hip,float stride,float mounted,float armed,Vec target,float recoil) {
    const auto far=rgb(42,27,23), jacket=rgb(63,38,28), near=rgb(83,49,32), rim=rgb(145,87,52);
    const Vec rearKnee=hip+lerp({-14-stride*.63f,38},{-9,22},mounted);
    const Vec frontKnee=hip+lerp({13+stride*.63f,39},{24,20},mounted);
    const Vec rearBoot=hip+lerp({-18-stride,73-std::max(0.f,stride)*.45f},{-17,49},mounted);
    const Vec frontBoot=hip+lerp({19+stride,73-std::max(0.f,-stride)*.45f},{12,49},mounted);
    taper(hip+Vec{-11,0},rearKnee,24,17,far);
    taper(rearKnee,rearBoot,17,12,far);
    taper(hip+Vec{10,0},frontKnee,25,17,jacket);
    taper(frontKnee,frontBoot,17,12,jacket);
    contour(rearBoot,{{-9,-16},{6,-17},{8,-7},{16,-2},{16,3},{-10,3}},far);
    contour(frontBoot,{{-9,-16},{6,-17},{8,-7},{17,-2},{17,3},{-10,3}},near);

    contour(hip,{{-29,12},{-24,-28},{-23,-57},{-11,-70},{5,-74},{24,-63},
                  {26,-37},{20,-16},{26,15},{9,12},{-6,8},{-18,14}},jacket);
    line(hip+Vec{18,-67},hip+Vec{25,-50},rim,1.5f);
    line(hip+Vec{23,-17},hip+Vec{25,10},rim,1.25f);
    contour(hip,{{-23,-12},{20,-11},{21,-3},{-24,-4}},far);
    contour(hip,{{9,-12},{17,-12},{17,-4},{9,-4}},rim);

    const Vec shoulder=hip+TrailFinale::shoulderOffset;
    const Vec restHand=hip+lerp({22-stride*.28f,-13},{54,-36},mounted);
    const Vec aimAxis=target-shoulder;
    const float distance=length(aimAxis);
    const Vec forward=distance>0 ? aimAxis*(1.f/distance) : Vec{1,0};
    const Vec aimHand=shoulder+forward*(TrailFinale::armReach-6*recoil)+Vec{0,-9*recoil};
    const Vec hand=lerp(restHand,aimHand,armed);
    const Vec elbow=lerp(hip+Vec{25,-37},lerp(shoulder,aimHand,.48f)+Vec{0,5},armed);
    taper(shoulder,elbow,21,15,near);
    taper(elbow,hand,15,11,near);
    line(elbow+Vec{0,-4},hand+Vec{0,-4},rim,1.2f);
    renderPrimitives::filled_circle(hand.x,hand.y,5.5f,rim);
    if (armed>.10f) taper(hand,hand+forward*(TrailFinale::barrelLength*armed),8,6,far);
    if (mounted>.8f) line(hand,hip+Vec{103,-29},far,1.f);

    contour(hip,{{-9,-67},{12,-68},{14,-83},{-8,-92}},near);
    contour(hip,{{-13,-105},{12,-105},{19,-97},{20,-91},{26,-84},{20,-82},
                  {19,-75},{9,-71},{-2,-76},{-12,-85}},near);
    contour(hip,{{-19,-105},{-14,-126},{-3,-131},{10,-127},{20,-130},{26,-115},{27,-105}},far);
    contour(hip,{{-36,-111},{-26,-115},{-14,-110},{21,-110},{37,-114},{41,-110},
                  {29,-105},{-25,-104}},jacket);
    line(hip+Vec{-13,-112},hip+Vec{25,-112},rim,1.4f);
}

void bellTower(float time,bool ready) {
    const Vec bell=TrailFinale::bellPosition;
    const Vec pivot=bell+Vec{0,-57};
    const float swing=time>=0 ? std::sin(time*10.f)*std::exp(-time*1.6f)*.23f : 0.f;
    const auto wood=rgb(83,50,32), woodLight=rgb(144,91,49);
    renderPrimitives::filled_ellipse(pivot.x+39,road-4,125,13,tint(20,12,7,.38f));
    line({bell.x+103,road-2},{bell.x+103,pivot.y-40},wood,23.f);
    line({bell.x+96,road-5},{bell.x+96,pivot.y-45},woodLight,2.5f);
    line({bell.x+101,pivot.y+52},{bell.x+29,pivot.y-24},wood,13.f);
    line({bell.x-56,pivot.y-30},{bell.x+122,pivot.y-30},wood,19.f);
    line({bell.x-56,pivot.y-36},{bell.x+120,pivot.y-36},woodLight,2.f);
    renderPrimitives::filled_circle(bell.x+103,pivot.y-30,3,woodLight);

    const auto previous=*al_get_current_transform();
    ALLEGRO_TRANSFORM transform;
    al_identity_transform(&transform);
    al_translate_transform(&transform,-pivot.x,-pivot.y);
    al_rotate_transform(&transform,swing);
    al_translate_transform(&transform,pivot.x,pivot.y);
    al_compose_transform(&transform,&previous);
    al_use_transform(&transform);
    line(pivot+Vec{0,-26},bell+Vec{0,-29},wood,6.f);
    renderPrimitives::circle(bell.x,bell.y-29,6,rgb(177,128,58),3.f);
    contour(bell,TrailFinale::bellOutline,rgb(171,115,49));
    contour(bell,{{3,-25},{12,-25},{20,-13},{22,5},{27,19},{12,21},{9,8}},rgb(118,69,39));
    line(bell+Vec{-20,1},bell+Vec{-10,-20},rgb(231,174,87),3.f);
    renderPrimitives::filled_ellipse(bell.x,bell.y+22,32,6,rgb(90,50,28));
    renderPrimitives::ellipse(bell.x,bell.y+22,31,5,rgb(207,148,68),1.5f);
    renderPrimitives::filled_circle(bell.x,bell.y+28,5,rgb(96,52,28));
    al_use_transform(&previous);
    if (ready)
        renderPrimitives::ellipse(bell.x,bell.y,43,43,tint(246,190,103,.48f),1.2f);
}

void hoofDust(const Horse& horse,float time) {
    for (unsigned i=0;i<12;++i) {
        const float age=std::fmod(time*1.75f+i*.177f,1.f);
        const float x=horse.x-62-age*(61+(i%4)*22);
        const float y=road-age*(12+(i%3)*9);
        renderPrimitives::filled_ellipse(x,y,12+age*12,3+age*6,tint(222,170,110,.15f*(1-age)*horse.activity));
    }
}
}

void GameRenderer::drawTrailFinale(const TrailFinale& finale,Vec mouse,int best,bool showUI) {
    using Phase=TrailFinale::Phase;
    const auto phase=finale.state();
    const float t=finale.age(),progress=finale.progress(),shot=finale.sinceShot();
    const auto cream=rgb(248,220,170);
    const auto dark=rgb(26,17,14);
    auto* backdrop=arena(9);
    const float pan=phase==Phase::Ride ? ease(progress)*47 : phase==Phase::Result ? 47.f : 0.f;
    al_draw_scaled_bitmap(backdrop,0,0,al_get_bitmap_width(backdrop),al_get_bitmap_height(backdrop),
                          -pan,0,1280+pan,720,0);
    renderPrimitives::filled_rectangle(0,0,1280,720,tint(75,33,16,.33f));
    for (unsigned i=0;i<12;++i) {
        const float fade=float(12-i)/12;
        renderPrimitives::rectangle(float(i)*5,float(i)*5,1280-float(i)*5,720-float(i)*5,tint(23,15,11,.12f*fade),5.f);
    }
    const float flight=finale.travelTime();
    const float bellAge=finale.hitBell() && shot>=flight ? shot-flight : -1.f;
    bellTower(bellAge,phase==Phase::Aim);

    if (phase!=Phase::Result) {
        Vec hip=TrailFinale::standingHip;
        float stride=0, mounted=0, armed=0;
        const bool hasHorse=phase==Phase::HorseApproach || phase==Phase::Mount || phase==Phase::Ride;
        if (phase==Phase::Approach) {
            hip.x=lerp(233,mark,ease(progress));
            stride=std::sin(t*12.f)*17.f*(1.f-ease((progress-.75f)*4.f));
            armed=ease((progress-.53f)*2.1f);
        } else if (phase==Phase::Aim) armed=1.f;
        else if (phase==Phase::Shot) armed=1.f-ease((t-.34f)/.72f);
        const Vec aim=phase==Phase::Aim ? mouse :
            phase==Phase::Shot ? finale.shotTarget() : TrailFinale::bellPosition;
        const float recoil=phase==Phase::Shot ? std::exp(-t*22.f) : 0.f;

        Horse horse{hitch,0,0,0};
        if (phase==Phase::HorseApproach) {
            horse.x=lerp(-119,hitch,ease(progress));
            horse.gait=t*12.f;
            horse.activity=ease(progress*7.f)*(1-ease((progress-.80f)*5.f));
            hip.x=lerp(mark,hitch-50,ease((progress-.52f)*2.1f));
            stride=std::sin(t*11.f)*9.f*(1-ease((progress-.84f)*6.f));
        } else if (phase==Phase::Mount) {
            const float rise=ease(progress);
            mounted=ease((progress-.26f)/.74f);
            hip=lerp({hitch-50,road-72},horse.seat(),rise);
            hip.y-=std::sin(progress*pi)*34.f;
            hip.x-=std::sin(progress*pi)*12.f;
        } else if (phase==Phase::Ride) {
            horse.x=hitch+(1490-hitch)*std::pow(progress,1.38f);
            horse.gait=t*17.5f;
            horse.activity=ease(progress*5.5f);
            mounted=1.f;
        }
        horse.bob=std::sin(horse.gait)*4.f*horse.activity;
        if (phase==Phase::Ride) hip=horse.seat();
        if (hasHorse) {
            hoofDust(horse,t);
            drawHorse(horse);
        }
        if (mounted<.35f)
            renderPrimitives::filled_ellipse(hip.x,road+1,30.f,6.f,tint(15,9,7,.42f));
        sheriff(hip,stride,mounted,armed,aim,recoil);
        if (phase==Phase::Shot && t<flight+.055f) {
            const Vec muzzle=finale.shotOrigin(), impact=finale.shotEnd();
            const Vec head=lerp(muzzle,impact,std::min(t/flight,1.f));
            const Vec tail=lerp(muzzle,impact,std::clamp((t-.055f)/flight,0.f,1.f));
            line(tail,head,tint(250,185,107,.9f),1.7f);
            if (t<.085f)
                renderPrimitives::filled_circle(muzzle.x,muzzle.y,12.f*(1-t/.085f),rgb(255,205,132));
        }
        if (bellAge>=0 && bellAge<.32f) {
            for (int i=0;i<8;++i) {
                const float angle=i*2.39996f;
                const float radius=bellAge*(67.f+i*8);
                const Vec spark=finale.shotEnd()+Vec{std::cos(angle)*radius,std::sin(angle)*radius};
                renderPrimitives::filled_circle(spark.x,spark.y,2.5f,tint(255,205,121,.9f-bellAge*2.3f));
            }
        }
    }

    renderPrimitives::filled_rectangle(0,0,1280,92,dark);
    renderPrimitives::filled_rectangle(0,607,1280,720,dark);
    if (!showUI) return;
    label(640,25,"最後一發",cream,3.4f);
    switch (phase) {
        case Phase::Approach: label(640,641,"對決結束了。",cream,1.9f); break;
        case Phase::Aim:
            label(640,627,"用滑鼠瞄準，點一下開槍。你只剩一發。",cream,1.9f);
            label(640,668,"打中鎮鐘加 500 分。",cream,1.7f);
            renderPrimitives::circle(mouse.x,mouse.y,11,cream,1.5f);
            line({mouse.x-17,mouse.y},{mouse.x+17,mouse.y},cream,1.f);
            line({mouse.x,mouse.y-17},{mouse.x,mouse.y+17},cream,1.f);
            break;
        case Phase::Shot:
            if (t>.21f) label(640,641,finale.hitBell() ? "鐘響了，消息一路傳回鎮上。" : "鐘沒響，這場對決已經結束。",cream,1.9f);
            break;
        case Phase::HorseApproach: break;
        case Phase::Mount: label(640,641,"新的傳奇誕生。",cream,1.9f); break;
        case Phase::Ride: label(640,641,"留下的背影沒有一絲傷痕。",cream,1.9f); break;
        case Phase::Result: {
            renderPrimitives::filled_rectangle(0,92,1280,607,tint(18,10,8,.75f));
            renderPrimitives::filled_rounded_rectangle(378,160,902,544,8,8,rgb(38,26,20));
            renderPrimitives::rounded_rectangle(378,160,902,544,8,8,rgb(157,110,63),2);
            label(640,193,"通關",cream,4.1f);
            char info[96];
            std::snprintf(info,sizeof(info),"對決分數 %d　｜　鎮鐘獎勵 +%d",
                          finale.baseScore(),finale.totalScore()-finale.baseScore());
            label(640,290,info,cream,1.95f);
            std::snprintf(info,sizeof(info),"總分 %d",finale.totalScore());
            label(640,354,info,cream,3.0f);
            std::snprintf(info,sizeof(info),"最高分 %d",best);
            label(640,425,info,cream,1.8f);
            label(640,641,"點一下或按 Enter 回主選單",cream,1.9f);
            break;
        }
        case Phase::Inactive: break;
    }
}
