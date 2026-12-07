#pragma once
#include "WindowLayout.h"
#include <iosfwd>

struct ALLEGRO_DISPLAY;

class RenderDiagnostics {
    std::ostream* out;
public:
    explicit RenderDiagnostics(std::ostream* output);
    ~RenderDiagnostics();
    void window(ALLEGRO_DISPLAY* display,const WindowLayout& layout) const;
};

void checkRenderErrors(const char* stage);
