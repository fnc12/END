// END @build fnc12 17/12/2026 The globals the engine's libraries expect the executable to define (the game defines them
// in GeneralsMD/Code/Main: SDL3Main.cpp, WinMain.cpp). No window: the handle stays null; no game text is read.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types (HWND)

#ifndef _WIN32
int __argc = 0;
char** __argv = nullptr;
#endif

HWND ApplicationHWnd = nullptr;
const Char* g_csfFile = "data/%s/generals.csf";
const Char* g_strFile = "data/Generals.str";

#ifdef SAGE_USE_SDL3
struct SDL_Window;
SDL_Window* TheSDL3Window = nullptr;
#endif
