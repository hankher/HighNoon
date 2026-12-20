#include "WindowMetrics.h"
#import <Cocoa/Cocoa.h>
#import <dispatch/dispatch.h>
#include <allegro5/allegro_osx.h>
#include <cmath>

WindowMetrics usableScreen() {
    __block WindowMetrics metrics{};
    dispatch_sync(dispatch_get_main_queue(), ^{
        NSScreen* screen=[NSScreen mainScreen];
        const NSRect available=[screen visibleFrame];
        metrics={int(available.size.width),int(available.size.height),float([screen backingScaleFactor])};
    });
    return metrics;
}

WindowMetrics windowMetrics(ALLEGRO_DISPLAY* display) {
    __block WindowMetrics metrics{};
    dispatch_sync(dispatch_get_main_queue(), ^{
        NSWindow* window=al_osx_get_window(display);
        const NSRect bounds=[[window contentView] bounds];
        metrics={int(std::lround(bounds.size.width)),int(std::lround(bounds.size.height)),
                 float([window backingScaleFactor])};
    });
    return metrics;
}
