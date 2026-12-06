#pragma once
#include <cmath>
#include <algorithm>
// Pure presentation math. Coordinates are normalized to the artwork.
struct ArtPoint {float x,y;};
inline float smooth01(float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
inline ArtPoint poseVertex(float u,float v,float draw,float aim,float hit,float fall){
 // Keep boots fixed during the standing animation; smoothly bend the upper silhouette.
 float upper=1-smooth01((v-.18f)/.65f);
 float arm=std::exp(-((u-.29f)*(u-.29f)*65+(v-.35f)*(v-.35f)*45));
 return {u+upper*hit*.035f+arm*draw*.045f, v+arm*draw*std::clamp(aim,-1.f,1.f)*.055f+upper*fall*.025f};
}
