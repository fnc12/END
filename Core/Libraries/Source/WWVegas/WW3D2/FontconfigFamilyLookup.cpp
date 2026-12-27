/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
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

#include "FontconfigFamilyLookup.h"

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#if !(defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE) && !defined(__EMSCRIPTEN__) && !defined(_WIN32)
#define END_HAS_FONTCONFIG 1
#include <fontconfig/fontconfig.h>
#include <strings.h>
#include <unistd.h>
#endif

std::optional<std::string> FontconfigFamilyLookup::findFontFile(std::string_view family, bool bold) const {
#if defined(END_HAS_FONTCONFIG)
    const std::string familyName(family);
    // fontconfig's current configuration, loaded once and kept by fontconfig: loading one per font would scan the
    // font directories again for every font the game creates.
    if (!FcInit()) {
        return std::nullopt;
    }
    std::optional<std::string> fontFile;
    if (FcPattern* pattern = FcPatternCreate()) {
        FcPatternAddString(pattern, FC_FAMILY, reinterpret_cast<const FcChar8*>(familyName.c_str()));
        FcPatternAddInteger(pattern, FC_WEIGHT, bold ? FC_WEIGHT_BOLD : FC_WEIGHT_REGULAR);
        FcPatternAddInteger(pattern, FC_SLANT, FC_SLANT_ROMAN);
        FcConfigSubstitute(nullptr, pattern, FcMatchPattern);
        FcDefaultSubstitute(pattern);
        FcResult result = FcResultNoMatch;
        if (FcPattern* font = FcFontMatch(nullptr, pattern, &result)) {
            bool sameFamily = false;
            FcChar8* matchedFamily = nullptr;
            for (int index = 0; FcPatternGetString(font, FC_FAMILY, index, &matchedFamily) == FcResultMatch; ++index) {
                if (matchedFamily != nullptr &&
                    strcasecmp(reinterpret_cast<const char*>(matchedFamily), familyName.c_str()) == 0) {
                    sameFamily = true;
                    break;
                }
            }
            int weight = FC_WEIGHT_REGULAR;
            FcPatternGetInteger(font, FC_WEIGHT, 0, &weight);
            const bool sameWeight = bold ? weight >= FC_WEIGHT_BOLD : weight < FC_WEIGHT_BOLD;
            FcChar8* file = nullptr;
            if (sameFamily && sameWeight && FcPatternGetString(font, FC_FILE, 0, &file) == FcResultMatch &&
                file != nullptr && access(reinterpret_cast<const char*>(file), R_OK) == 0) {
                fontFile = reinterpret_cast<const char*>(file);
            }
            FcPatternDestroy(font);
        }
        FcPatternDestroy(pattern);
    }
    return fontFile;
#else
    (void)family;
    (void)bold;
    return std::nullopt;
#endif
}
