#pragma once
#include <array>
#include <cmath>
#include <algorithm>
// Position-based animation for a fictional character, in original sprite pixels.
class Ragdoll {
public:
 enum Node { Hip, Shoulder, Head, ElbowL, HandL, KneeL, FootL, KneeR, FootR, ElbowR, HandR, Count };
 struct Point {
  float x=0,y=0,z=0;
  Point operator+(Point b) const { return {x+b.x,y+b.y,z+b.z}; }
  Point operator-(Point b) const { return {x-b.x,y-b.y,z-b.z}; }
  Point operator*(float s) const { return {x*s,y*s,z*s}; }
 };
 static float dot(Point a, Point b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
 static Point cross(Point a, Point b) {
  return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
 }
 static Point project(Point p) {
  const float scale=690.f/(690.f-std::clamp(p.z,-120.f,120.f));
  return {180+(p.x-180)*scale,480+(p.y-480)*scale,p.z};
 }
 struct Link {int a,b;float length;};
 inline static constexpr std::array<Point,Count> rest{{
  {180,285,0},{180,150,2},{180,120,2},{118,238,16},{115,285,18},{137,365,17},
  {137,459,22},{218,365,-14},{222,459,-20},{218,205,-15},{250,225,-19}
 }};
 std::array<Point,Count> p{},prev{};
 std::array<Link,11> links{};
 bool active=false, bodyOnGround=false; float accumulator=0;
 static float norm(Point a){return std::sqrt(dot(a,a));}
 void start(){
  p=rest;
  constexpr int pairs[][2]={{Hip,Shoulder},{Shoulder,Head},{Shoulder,ElbowL},{ElbowL,HandL},{Hip,KneeL},{KneeL,FootL},{Hip,KneeR},{KneeR,FootR},{Shoulder,ElbowR},{ElbowR,HandR},{Hip,Head}};
  for(std::size_t i=0;i<links.size();++i){int a=pairs[i][0],b=pairs[i][1];links[i]={a,b,norm(p[a]-p[b])};}
  prev=p;
  for(int i=0;i<Count;++i) prev[i].x+=(480-p[i].y)*.022f;
  // Seed a small knee bend and let the off hand follow the falling torso.
  prev[KneeL].x-=1.4f;
  prev[KneeR].x-=.7f;
  prev[HandR].y-=1.3f;
  active=true;bodyOnGround=false;accumulator=0;
 }
 void startFromImpact(float lean, float speed, float spin, float lift, float twist=0) {
  start();
  const auto hip = rest[Hip];
  const float radians = std::clamp(lean,-.68f,.68f);
  for (int i=0; i<Count; ++i) {
   const Point offset = rest[i]-hip;
   const bool foot = i==FootL || i==FootR;
   const bool knee = i==KneeL || i==KneeR;
   const float a = radians*(foot ? .06f : knee ? .42f : 1.f);
   const float yaw=twist*(foot ? .16f : knee ? .50f : 1.f);
   const Point rolled{offset.x*std::cos(a)-offset.y*std::sin(a),
                      offset.x*std::sin(a)+offset.y*std::cos(a),offset.z};
   const Point rotated{rolled.x*std::cos(yaw)+rolled.z*std::sin(yaw),rolled.y,
                       rolled.z*std::cos(yaw)-rolled.x*std::sin(yaw)};
   p[i] = hip + rotated + Point{0, lift*(foot ? .1f : 1.f)};
   constexpr float step = 1.f/120;
   const float grip = foot ? .28f : knee ? .69f : 1.f;
   const Point velocity{(speed-spin*rotated.y)*grip,spin*rotated.x*grip,
                        (twist*92.f-rotated.x*twist*1.7f)*grip};
   prev[i] = p[i] - velocity*step;
  }
 }
 void push(Point contact, Point velocity) {
  if (!active) return;
  for (int i=0; i<Count; ++i) {
   const float distance=norm(p[i]-contact);
   const float weight=std::max(0.f,1.f-distance/92.f);
   prev[i]=prev[i]-velocity*(weight/120.f);
  }
 }
 void step(float dt) {
  if (!active) return;
  accumulator+=std::min(dt,.1f);
  constexpr float interval=1.f/120;
  while (accumulator>=interval) {
   accumulator-=interval;
   for (int i=0;i<Count;++i) {
    const Point old=p[i];
    const Point velocity=(p[i]-prev[i])*.985f;
    p[i]=p[i]+velocity+Point{0,1800*interval*interval};
    p[i].z=std::clamp(p[i].z,-119.f,119.f);
    prev[i]=old;
   }
   for (int iteration=0;iteration<14;++iteration) {
    for (auto link:links) {
     const Point delta=p[link.b]-p[link.a];
     const float distance=norm(delta);
     if (distance<=1e-5f) continue;
     const Point adjustment=delta*((distance-link.length)/distance*.5f);
     p[link.a]=p[link.a]+adjustment;
     p[link.b]=p[link.b]-adjustment;
    }
    const Point torso=p[Shoulder]-p[Hip];
    const bool fallen=p[Hip].y>359.f && std::abs(torso.x)>std::abs(torso.y);
    constexpr std::array<float,Count> limits{420.f,418.f,435.f,451.f,459.f,451.f,
                                              465.f,451.f,465.f,451.f,459.f};
    for (int i=0;i<Count;++i) {
     if (p[i].y<=limits[i]) continue;
     const bool torsoContact=i==Hip || i==Shoulder;
     const bool braceContact=i==ElbowL || i==ElbowR || i==HandL || i==HandR ||
                             i==KneeL || i==KneeR;
     bodyOnGround=bodyOnGround || torsoContact || (fallen && braceContact);
     p[i].y=limits[i];
     prev[i].x=p[i].x-(p[i].x-prev[i].x)*.58f;
     prev[i].y=limits[i];
     prev[i].z=p[i].z-(p[i].z-prev[i].z)*.53f;
    }
   }
  }
 }
 float angle(int a,int b,Point rest)const{Point d=p[b]-p[a];return std::atan2(d.y,d.x)-std::atan2(rest.y,rest.x);}
};
