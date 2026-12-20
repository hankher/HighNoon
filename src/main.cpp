#ifdef __APPLE__
// The Allegro entry point runs Cocoa on the main thread.
#include <allegro5/allegro.h>
#endif

int runGame();
int main(int, char**) {
    return runGame();
}
