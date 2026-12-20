#pragma once
#include <allegro5/allegro_primitives.h>

namespace renderPrimitives {
class Stream {
public:
    Stream();
    ~Stream();
    Stream(const Stream&)=delete;
    Stream& operator=(const Stream&)=delete;
    unsigned vao=0;
    int capacity=0;
    ALLEGRO_VERTEX_BUFFER* buffer=nullptr;
};

void prim(const ALLEGRO_VERTEX* v,const ALLEGRO_VERTEX_DECL*,ALLEGRO_BITMAP* texture,int start,int end,int type);
void indexed_prim(const ALLEGRO_VERTEX* v,const ALLEGRO_VERTEX_DECL*,ALLEGRO_BITMAP* texture,const int* indices,int count,int type);
void filled_rectangle(float x,float y,float X,float Y,ALLEGRO_COLOR c);
void filled_triangle(float x,float y,float X,float Y,float a,float b,ALLEGRO_COLOR c);
void line(float x,float y,float X,float Y,ALLEGRO_COLOR c,float t);
void arc(float x,float y,float r,float begin,float sweep,ALLEGRO_COLOR c,float t);
void ellipse(float x,float y,float rx,float ry,ALLEGRO_COLOR c,float t);
void circle(float x,float y,float r,ALLEGRO_COLOR c,float t);
void filled_ellipse(float x,float y,float rx,float ry,ALLEGRO_COLOR c);
void filled_circle(float x,float y,float r,ALLEGRO_COLOR c);
void rectangle(float x,float y,float X,float Y,ALLEGRO_COLOR c,float t);
void rounded_rectangle(float x,float y,float X,float Y,float rx,float ry,ALLEGRO_COLOR c,float t);
void filled_rounded_rectangle(float x,float y,float X,float Y,float rx,float ry,ALLEGRO_COLOR c);
void filled_polygon(const float* xy,int n,ALLEGRO_COLOR c);
}
