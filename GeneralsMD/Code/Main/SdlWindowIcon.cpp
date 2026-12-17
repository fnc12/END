/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// GeneralsX @feature fnc12 10/12/2026 END's icon on the game's window on macOS and Linux (SdlWindowIcon.h).

#include "SdlWindowIcon.h"

#include "EndWindowIconImage.h"

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <cstdio>

void SdlWindowIcon::applyTo(SDL_Window& window) const {
    SDL_IOStream* stream = SDL_IOFromConstMem(endWindowIconImage.data(), endWindowIconImage.size());
    if (stream == nullptr) {
        fprintf(stderr, "WARNING: END's window icon: %s\n", SDL_GetError());
        return;
    }
    SDL_Surface* surface = IMG_Load_IO(stream, true);
    if (surface == nullptr) {
        fprintf(stderr, "WARNING: END's window icon could not be read: %s\n", SDL_GetError());
        return;
    }
    if (SDL_SetWindowIcon(&window, surface)) {
        fprintf(stderr, "INFO: END's window icon set (%dx%d)\n", surface->w, surface->h);
    } else {
        fprintf(stderr, "WARNING: END's window icon could not be set: %s\n", SDL_GetError());
    }
    SDL_DestroySurface(surface);
}
