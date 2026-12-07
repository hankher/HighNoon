#include <GL/glew.h>
#include "RenderPrimitives.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace renderPrimitives {
namespace {
thread_local Stream* stream=nullptr;
constexpr float turn=6.28318530718f;

ALLEGRO_VERTEX vertex(float x,float y,ALLEGRO_COLOR color) {
    return {x,y,0,0,0,color};
}

void draw(const ALLEGRO_VERTEX* vertices,ALLEGRO_BITMAP* texture,int start,int end,int type) {
    const int count=end-start;
    if (count<=0) return;
    GLint vao=0,arrayBuffer=0;
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&arrayBuffer);
    if (count>stream->capacity) {
        if (stream->buffer) al_destroy_vertex_buffer(stream->buffer);
        stream->capacity=std::max(256,count*2);
        stream->buffer=al_create_vertex_buffer(nullptr,nullptr,stream->capacity,ALLEGRO_PRIM_BUFFER_STREAM);
        if (!stream->buffer) throw std::runtime_error("Core Profile primitive VBO could not be created");
    }
    auto* dest=al_lock_vertex_buffer(stream->buffer,0,count,ALLEGRO_LOCK_WRITEONLY);
    if (!dest) throw std::runtime_error("Core Profile primitive VBO could not be locked");
    std::memcpy(dest,vertices+start,count*sizeof(ALLEGRO_VERTEX));
    al_unlock_vertex_buffer(stream->buffer);
    // Allegro's VBO draw configures attributes but assumes the caller has bound a VAO.
    glBindVertexArray(stream->vao);
    al_draw_vertex_buffer(stream->buffer,texture,0,count,type);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,arrayBuffer);
}

int segments(float radius,float sweep) {
    // Keep the chord error below a logical pixel, including large UI rings.
    return std::clamp(int(std::ceil(std::abs(sweep)*std::sqrt(std::max(1.f,radius)*2.f))),8,384);
}

void ellipseRange(float x,float y,float rx,float ry,float start,float sweep,ALLEGRO_COLOR c,float thickness) {
    const int count=segments(std::max(rx,ry),sweep)+1;
    std::vector<ALLEGRO_VERTEX> points(count*(thickness>0 ? 2 : 1)+(thickness>0 ? 0 : 1));
    const int offset=thickness>0 ? 0 : 1;
    if (offset) points.front()=vertex(x,y,c);
    for (auto& point:points) point.color=c;
    al_calculate_arc(&points[offset].x,sizeof(ALLEGRO_VERTEX),x,y,rx,ry,start,sweep,thickness,count);
    draw(points.data(),nullptr,0,int(points.size()),thickness>0 ? ALLEGRO_PRIM_TRIANGLE_STRIP : ALLEGRO_PRIM_TRIANGLE_FAN);
}

void rounded(float x,float y,float X,float Y,float rx,float ry,ALLEGRO_COLOR c,float t) {
    const float cornerX[]{X-rx,x+rx,x+rx,X-rx};
    const float cornerY[]{Y-ry,Y-ry,y+ry,y+ry};
    const int count=rx>0 && ry>0 ? segments(std::max(rx,ry),turn/4) : 1;
    std::vector<ALLEGRO_VERTEX> points;
    const bool filled=t<=0;
    if (filled) points.push_back(vertex((x+X)/2,(y+Y)/2,c));
    for (int side=0;side<4;++side) for (int i=0;i<count;++i) {
        const float a=(side+float(i)/std::max(1,count-1))*turn/4;
        const float dx=std::cos(a),dy=std::sin(a);
        if (filled) points.push_back(vertex(cornerX[side]+rx*dx,cornerY[side]+ry*dy,c));
        else {
            const float signX=rx>0 ? dx : (side==0 || side==3 ? 1.f : -1.f);
            const float signY=ry>0 ? dy : (side<=1 ? 1.f : -1.f);
            for (float edge:{t/2,-t/2})
                points.push_back(vertex(cornerX[side]+rx*dx+edge*signX,cornerY[side]+ry*dy+edge*signY,c));
        }
    }
    const auto closing=points[filled ? 1 : 0], inner=points[1];
    points.push_back(closing);
    if (!filled) points.push_back(inner);
    draw(points.data(),nullptr,0,int(points.size()),filled ? ALLEGRO_PRIM_TRIANGLE_FAN : ALLEGRO_PRIM_TRIANGLE_STRIP);
}

void polygon(const float* xy,int n,ALLEGRO_COLOR c) {
    struct Mesh { const float* xy; ALLEGRO_COLOR color; std::vector<ALLEGRO_VERTEX> vertices; } mesh{xy,c,{}};
    const int counts[]{n,0};
    al_triangulate_polygon(xy,2*sizeof(float),counts,[](int a,int b,int c,void* data) {
        auto& mesh=*static_cast<Mesh*>(data);
        for (int i:{a,b,c}) mesh.vertices.push_back(vertex(mesh.xy[2*i],mesh.xy[2*i+1],mesh.color));
    },&mesh);
    draw(mesh.vertices.data(),nullptr,0,int(mesh.vertices.size()),ALLEGRO_PRIM_TRIANGLE_LIST);
}
}

Stream::Stream() {
    GLint profile=0;
    glGetIntegerv(GL_CONTEXT_PROFILE_MASK,&profile);
    if (profile&GL_CONTEXT_CORE_PROFILE_BIT) {
        glGenVertexArrays(1,&vao);
        if (!vao) throw std::runtime_error("Core Profile primitive VAO could not be created");
        stream=this;
    }
}
Stream::~Stream() {
    if (!vao) return;
    stream=nullptr;
    if (buffer) al_destroy_vertex_buffer(buffer);
    glDeleteVertexArrays(1,&vao);
}

void prim(const ALLEGRO_VERTEX* v,const ALLEGRO_VERTEX_DECL* decl,ALLEGRO_BITMAP* texture,int start,int end,int type) {
    if (stream) draw(v,texture,start,end,type);
    else al_draw_prim(v,decl,texture,start,end,type);
}

void indexed_prim(const ALLEGRO_VERTEX* v,const ALLEGRO_VERTEX_DECL* decl,ALLEGRO_BITMAP* texture,const int* indices,int count,int type) {
    if (!stream) { al_draw_indexed_prim(v,decl,texture,indices,count,type); return; }
    std::vector<ALLEGRO_VERTEX> vertices;
    vertices.reserve(count);
    for (int i=0;i<count;++i) vertices.push_back(v[indices[i]]);
    draw(vertices.data(),texture,0,count,type);
}

void filled_rectangle(float x,float y,float X,float Y,ALLEGRO_COLOR c) {
    if (!stream) { al_draw_filled_rectangle(x,y,X,Y,c); return; }
    const ALLEGRO_VERTEX v[]{vertex(x,y,c),vertex(X,y,c),vertex(X,Y,c),vertex(x,Y,c)}; draw(v,nullptr,0,4,ALLEGRO_PRIM_TRIANGLE_FAN);
}
void filled_triangle(float x,float y,float X,float Y,float a,float b,ALLEGRO_COLOR c) {
    if (!stream) { al_draw_filled_triangle(x,y,X,Y,a,b,c); return; }
    const ALLEGRO_VERTEX v[]{vertex(x,y,c),vertex(X,Y,c),vertex(a,b,c)}; draw(v,nullptr,0,3,ALLEGRO_PRIM_TRIANGLE_LIST);
}
void line(float x,float y,float X,float Y,ALLEGRO_COLOR c,float t) {
    if (!stream) { al_draw_line(x,y,X,Y,c,t); return; }
    const float l=std::hypot(X-x,Y-y); if (t<=0 || l==0) return; const float dx=(Y-y)*t/(2*l),dy=(x-X)*t/(2*l); const ALLEGRO_VERTEX v[]{vertex(x+dx,y+dy,c),vertex(X+dx,Y+dy,c),vertex(X-dx,Y-dy,c),vertex(x-dx,y-dy,c)}; draw(v,nullptr,0,4,ALLEGRO_PRIM_TRIANGLE_FAN);
}
void arc(float x,float y,float r,float begin,float sweep,ALLEGRO_COLOR c,float t) {
    if (!stream) { al_draw_arc(x,y,r,begin,sweep,c,t); return; }
    ellipseRange(x,y,r,r,begin,sweep,c,t);
}
void ellipse(float x,float y,float rx,float ry,ALLEGRO_COLOR c,float t) {
    if (!stream) { al_draw_ellipse(x,y,rx,ry,c,t); return; }
    ellipseRange(x,y,rx,ry,0,turn,c,t);
}
void circle(float x,float y,float r,ALLEGRO_COLOR c,float t) {
    if (!stream) { al_draw_circle(x,y,r,c,t); return; }
    ellipseRange(x,y,r,r,0,turn,c,t);
}
void filled_ellipse(float x,float y,float rx,float ry,ALLEGRO_COLOR c) {
    if (!stream) { al_draw_filled_ellipse(x,y,rx,ry,c); return; }
    ellipseRange(x,y,rx,ry,0,turn,c,0);
}
void filled_circle(float x,float y,float r,ALLEGRO_COLOR c) {
    if (!stream) { al_draw_filled_circle(x,y,r,c); return; }
    ellipseRange(x,y,r,r,0,turn,c,0);
}
void rectangle(float x,float y,float X,float Y,ALLEGRO_COLOR c,float t) {
    if (!stream) { al_draw_rectangle(x,y,X,Y,c,t); return; }
    rounded(x,y,X,Y,0,0,c,t);
}
void rounded_rectangle(float x,float y,float X,float Y,float rx,float ry,ALLEGRO_COLOR c,float t) {
    if (!stream) { al_draw_rounded_rectangle(x,y,X,Y,rx,ry,c,t); return; }
    rounded(x,y,X,Y,rx,ry,c,t);
}
void filled_rounded_rectangle(float x,float y,float X,float Y,float rx,float ry,ALLEGRO_COLOR c) {
    if (!stream) { al_draw_filled_rounded_rectangle(x,y,X,Y,rx,ry,c); return; }
    rounded(x,y,X,Y,rx,ry,c,0);
}
void filled_polygon(const float* xy,int n,ALLEGRO_COLOR c) {
    if (!stream) { al_draw_filled_polygon(xy,n,c); return; }
    polygon(xy,n,c);
}
}
