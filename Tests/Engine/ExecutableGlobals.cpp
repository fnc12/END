// END @build fnc12 17/12/2026 The globals the engine's libraries expect the executable to define (the game defines them
// in GeneralsMD/Code/Main: SDL3Main.cpp, WinMain.cpp). No window: the handle stays null; no game text is read.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types (HWND)

#ifndef _WIN32
int __argc = 0;
char** __argv = nullptr;
#endif

HWND ApplicationHWnd = nullptr;

#ifdef _WIN32
// END @bugfix fnc12 17/12/2026 Windows: the stack dump (StackDump.cpp) prints WinMain's address, so the engine's
// library refers to it; the tests start from main (EngineTestMain.cpp), this one is never called.
Int APIENTRY WinMain(HINSTANCE instance, HINSTANCE previousInstance, LPSTR commandLine, Int showCommand) {
    return 0;
}
#endif
const Char* g_csfFile = "data/%s/generals.csf";
const Char* g_strFile = "data/Generals.str";

#ifdef SAGE_USE_SDL3
struct SDL_Window;
SDL_Window* TheSDL3Window = nullptr;
#endif
