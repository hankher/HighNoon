#include <GL/glew.h>
#include "RenderDiagnostics.h"
#include "WindowMetrics.h"
#include <ostream>
#include <iomanip>

namespace {
thread_local std::ostream* diagnosticLog=nullptr;
thread_local unsigned errorCount=0;
}

RenderDiagnostics::RenderDiagnostics(std::ostream* output) : out(output) {
    diagnosticLog=out;
    errorCount=0;
    if (!out) return;
    GLint profile=0;
    glGetIntegerv(GL_CONTEXT_PROFILE_MASK,&profile);
    *out<<"Render GL: version="<<glGetString(GL_VERSION)<<" renderer="<<glGetString(GL_RENDERER)
        <<" GLSL="<<glGetString(GL_SHADING_LANGUAGE_VERSION)
        <<" profile="<<((profile&GL_CONTEXT_CORE_PROFILE_BIT) ? "core" : "compatibility")<<'\n';
    checkRenderErrors("renderer initialization");
}

RenderDiagnostics::~RenderDiagnostics() {
    if (out) *out<<"Render diagnostics: GL errors="<<errorCount<<'\n';
    diagnosticLog=nullptr;
}

void RenderDiagnostics::window(ALLEGRO_DISPLAY* display,const WindowLayout& layout) const {
    if (!out) return;
    const auto metrics=windowMetrics(display);
    auto* target=al_get_backbuffer(display);
    GLint viewport[4]{},fbo=0,samples=0;
    glGetIntegerv(GL_VIEWPORT,viewport);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&fbo);
    glGetIntegerv(GL_SAMPLES,&samples);
    *out<<"Render window: window="<<metrics.width<<'x'<<metrics.height
        <<" backing_scale="<<metrics.backingScale<<" display="<<al_get_display_width(display)
        <<'x'<<al_get_display_height(display)<<" framebuffer="<<al_get_bitmap_width(target)
        <<'x'<<al_get_bitmap_height(target)<<" logical="<<layout.width<<'x'<<layout.height
        <<" viewport="<<viewport[0]<<','<<viewport[1]<<','<<viewport[2]<<','<<viewport[3]
        <<" content="<<layout.x<<','<<layout.y<<','<<layout.w<<','<<layout.h
        <<" scale="<<layout.scale()<<" fbo="<<fbo<<" samples="<<samples<<'\n';
    checkRenderErrors("window");
}

void checkRenderErrors(const char* stage) {
    if (!diagnosticLog) return;
    while (const auto error=glGetError()) {
        if (++errorCount<=48)
            *diagnosticLog<<"GL error "<<stage<<": 0x"<<std::hex<<error<<std::dec<<'\n';
    }
}
