#pragma once
#include <cmath>

struct Vec { float x=0,y=0; Vec operator+(Vec b)const{return {x+b.x,y+b.y};} Vec operator-(Vec b)const{return {x-b.x,y-b.y};} Vec operator*(float s)const{return {x*s,y*s};} };
inline float length(Vec v){return std::sqrt(v.x*v.x+v.y*v.y);}
inline float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }
