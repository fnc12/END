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

// GeneralsX @bugfix fnc12 10/12/2026 The resolution of a game that has none chosen (Common/DefaultResolutionChoice.h).

#include "Common/DefaultResolutionChoice.h"

#include <algorithm>
#include <optional>

DisplayResolution DefaultResolutionChoice::choose(const DisplayResolution& desktopResolution,
                                                  const std::vector<DisplayResolution>& supportedResolutions,
                                                  const DisplayResolution& fallbackResolution) const {
    if (desktopResolution.width <= 0 || desktopResolution.height <= 0) {
        return fallbackResolution;
    }
    // No list to check against: the desktop's (the device falls back to a safe mode itself if it refuses it).
    if (supportedResolutions.empty()) {
        return desktopResolution;
    }
    std::optional<DisplayResolution> sameShapeResolution;
    std::optional<DisplayResolution> fittingResolution;
    for (const DisplayResolution& supportedResolution: supportedResolutions) {
        if (supportedResolution == desktopResolution) {
            return desktopResolution;
        }
        if (!this->fits(supportedResolution, desktopResolution)) {
            continue;
        }
        if (this->sameShape(supportedResolution, desktopResolution) &&
            (!sameShapeResolution.has_value() || this->area(supportedResolution) > this->area(*sameShapeResolution))) {
            sameShapeResolution = supportedResolution;
        }
        if (!fittingResolution.has_value() || this->area(supportedResolution) > this->area(*fittingResolution)) {
            fittingResolution = supportedResolution;
        }
    }
    if (sameShapeResolution.has_value()) {
        return *sameShapeResolution;
    }
    return fittingResolution.value_or(fallbackResolution);
}

DisplayResolution
DefaultResolutionChoice::chooseAtStart(ResolutionSource resolutionSource,
                                       const DisplayResolution& gameResolution,
                                       const DisplayResolution& desktopResolution,
                                       const std::vector<DisplayResolution>& supportedResolutions) const {
    switch (resolutionSource) {
        case ResolutionSource::CommandLine:
            return gameResolution;
        case ResolutionSource::OptionsFile:
            if (supportedResolutions.empty() ||
                std::find(supportedResolutions.begin(), supportedResolutions.end(), gameResolution) !=
                    supportedResolutions.end()) {
                return gameResolution;
            }
            break;
        case ResolutionSource::GameData:
            break;
    }
    return this->choose(desktopResolution, supportedResolutions, gameResolution);
}

bool DefaultResolutionChoice::fits(const DisplayResolution& displayResolution,
                                   const DisplayResolution& desktopResolution) const {
    return displayResolution.width > 0 && displayResolution.height > 0 &&
           displayResolution.width <= desktopResolution.width && displayResolution.height <= desktopResolution.height;
}

bool DefaultResolutionChoice::sameShape(const DisplayResolution& displayResolution,
                                        const DisplayResolution& desktopResolution) const {
    return this->area(DisplayResolution{displayResolution.width, desktopResolution.height}) ==
           this->area(DisplayResolution{desktopResolution.width, displayResolution.height});
}

long long DefaultResolutionChoice::area(const DisplayResolution& displayResolution) const {
    return static_cast<long long>(displayResolution.width) * displayResolution.height;
}
