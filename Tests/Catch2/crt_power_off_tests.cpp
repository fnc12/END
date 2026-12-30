// The old TV's switch-off that closes the game: its timing (GameClient/CrtPowerOffCurve.h) and its star
// (GameClient/CrtPowerOffStar.h).
#include <catch2/catch_all.hpp>

#include "GameClient/CrtPowerOffCurve.h"
#include "GameClient/CrtPowerOffStar.h"

using Catch::Matchers::WithinAbs;

namespace {
    void requireFrame(const CrtPowerOffFrame& actual, const CrtPowerOffFrame& expected) {
        REQUIRE_THAT(actual.verticalScale, WithinAbs(expected.verticalScale, 0.0001));
        REQUIRE_THAT(actual.horizontalScale, WithinAbs(expected.horizontalScale, 0.0001));
        REQUIRE_THAT(actual.brightness, WithinAbs(expected.brightness, 0.0001));
        REQUIRE_THAT(actual.whiteness, WithinAbs(expected.whiteness, 0.0001));
        REQUIRE_THAT(actual.starSize, WithinAbs(expected.starSize, 0.0001));
        REQUIRE_THAT(actual.starOpacity, WithinAbs(expected.starOpacity, 0.0001));
    }

    CrtPowerOffFrame frame(float verticalScale,
                           float horizontalScale,
                           float brightness,
                           float whiteness,
                           float starSize,
                           float starOpacity) {
        CrtPowerOffFrame crtPowerOffFrame;
        crtPowerOffFrame.verticalScale = verticalScale;
        crtPowerOffFrame.horizontalScale = horizontalScale;
        crtPowerOffFrame.brightness = brightness;
        crtPowerOffFrame.whiteness = whiteness;
        crtPowerOffFrame.starSize = starSize;
        crtPowerOffFrame.starOpacity = starOpacity;
        return crtPowerOffFrame;
    }
}

TEST_CASE("CrtPowerOffCurve", "[durationSeconds]") {
    SECTION("the given duration") {
        REQUIRE(CrtPowerOffCurve(2.5f).durationSeconds() == 2.5f);
    }
    SECTION("never zero or negative") {
        const float duration = GENERATE(0.0f, -1.0f);
        REQUIRE(CrtPowerOffCurve(duration).durationSeconds() > 0.0f);
    }
}

TEST_CASE("CrtPowerOffCurve", "[frameAt]") {
    const CrtPowerOffCurve crtPowerOffCurve(1.0f);
    const float line = CrtPowerOffCurve::lineScale;
    const float star = CrtPowerOffCurve::largestStarSize;
    const float bright = CrtPowerOffCurve::lineBrightness;
    SECTION("the start and before it: the picture as it was") {
        const float seconds = GENERATE(-1.0f, 0.0f);
        requireFrame(crtPowerOffCurve.frameAt(seconds), frame(1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f));
    }
    SECTION(
        "the picture collapses: halfway its height falls by a quarter, it brightens by a quarter, an eighth white") {
        requireFrame(crtPowerOffCurve.frameAt(0.15f),
                     frame(1.0f - (1.0f - line) * 0.25f, 0.975f, 1.0f + (bright - 1.0f) * 0.25f, 0.125f, 0.0f, 0.0f));
    }
    SECTION("the line: the picture squeezed to its thinnest, white, the star not yet there") {
        requireFrame(crtPowerOffCurve.frameAt(0.3f), frame(line, 0.95f, bright, 1.0f, 0.0f, 0.0f));
    }
    SECTION("the line shrinks into the centre while the star grows") {
        // Halfway: the width falls by a quarter of the line's, the star is half grown (smooth step of 0.5).
        requireFrame(crtPowerOffCurve.frameAt(0.425f), frame(line, 0.95f * 0.75f, bright, 1.0f, star * 0.5f, 0.5f));
    }
    SECTION("the point: no line left, the star at its largest") {
        requireFrame(crtPowerOffCurve.frameAt(0.55f), frame(0.0f, 0.0f, bright, 1.0f, star, 1.0f));
    }
    SECTION("the star shrinks and dissolves") {
        const float fade = 0.5f;
        requireFrame(crtPowerOffCurve.frameAt(0.55f + 0.45f * fade),
                     frame(0.0f, 0.0f, bright, 1.0f, star * (1.0f - fade), (1.0f - fade) * (1.0f - fade)));
    }
    SECTION("the end and after it: black") {
        const float seconds = GENERATE(1.0f, 5.0f);
        requireFrame(crtPowerOffCurve.frameAt(seconds), frame(0.0f, 0.0f, bright, 1.0f, 0.0f, 0.0f));
    }
    SECTION("a longer switch-off: the same frames at the same parts of its duration") {
        const CrtPowerOffCurve slowCurve(6.0f);
        const float part = GENERATE(0.1f, 0.3f, 0.4f, 0.55f, 0.8f, 1.0f);
        requireFrame(slowCurve.frameAt(part * 6.0f), crtPowerOffCurve.frameAt(part));
    }
    SECTION("the picture only shrinks, the star grows to the point and then only shrinks") {
        CrtPowerOffFrame previous = crtPowerOffCurve.frameAt(0.0f);
        for (int step = 1; step <= 1000; ++step) {
            const float seconds = static_cast<float>(step) / 1000.0f;
            const CrtPowerOffFrame current = crtPowerOffCurve.frameAt(seconds);
            REQUIRE(current.verticalScale <= previous.verticalScale);
            REQUIRE(current.horizontalScale <= previous.horizontalScale);
            REQUIRE(current.brightness >= previous.brightness);
            if (seconds <= 0.55f) {
                REQUIRE(current.starSize >= previous.starSize);
            } else {
                REQUIRE(current.starSize <= previous.starSize);
                REQUIRE(current.starOpacity <= previous.starOpacity);
            }
            previous = current;
        }
    }
}

TEST_CASE("CrtPowerOffCurve", "[finishedAt]") {
    const CrtPowerOffCurve crtPowerOffCurve(0.7f);
    SECTION("before the end: playing") {
        const float seconds = GENERATE(-1.0f, 0.0f, 0.35f, 0.69f);
        REQUIRE_FALSE(crtPowerOffCurve.finishedAt(seconds));
    }
    SECTION("from the end on: finished") {
        const float seconds = GENERATE(0.7f, 0.71f, 10.0f);
        REQUIRE(crtPowerOffCurve.finishedAt(seconds));
    }
}

TEST_CASE("CrtPowerOffStar", "[intensityAt]") {
    const CrtPowerOffStar crtPowerOffStar;
    SECTION("the centre: full brightness") {
        REQUIRE_THAT(crtPowerOffStar.intensityAt(0.0f, 0.0f), WithinAbs(1.0, 0.0001));
    }
    SECTION("the edges of the square: dark") {
        const float along = GENERATE(-1.0f, -0.5f, 0.0f, 0.5f, 1.0f);
        REQUIRE_THAT(crtPowerOffStar.intensityAt(1.0f, along), WithinAbs(0.0, 0.001));
        REQUIRE_THAT(crtPowerOffStar.intensityAt(along, -1.0f), WithinAbs(0.0, 0.001));
    }
    SECTION("four rays along the axes, the same on each side") {
        const float distance = GENERATE(0.2f, 0.5f, 0.8f);
        const float ray = crtPowerOffStar.intensityAt(distance, 0.0f);
        REQUIRE(ray > 0.0f);
        REQUIRE_THAT(crtPowerOffStar.intensityAt(-distance, 0.0f), WithinAbs(ray, 0.0001));
        REQUIRE_THAT(crtPowerOffStar.intensityAt(0.0f, distance), WithinAbs(ray, 0.0001));
        REQUIRE_THAT(crtPowerOffStar.intensityAt(0.0f, -distance), WithinAbs(ray, 0.0001));
        // Between the rays, at the same distance from the centre: far darker.
        const float diagonal = distance * 0.7071f;
        REQUIRE(crtPowerOffStar.intensityAt(diagonal, diagonal) < ray * 0.25f);
    }
    SECTION("a ray dims away from the centre") {
        REQUIRE(crtPowerOffStar.intensityAt(0.6f, 0.0f) < crtPowerOffStar.intensityAt(0.3f, 0.0f));
    }
    SECTION("the edges between the rays are hyperbolas: x * y = 1 / 40 is where a ray ends") {
        // Away from the round glow in the centre.
        const float x = GENERATE(0.4f, 0.6f, 0.8f);
        const float y = 1.0f / (40.0f * x);
        REQUIRE_THAT(crtPowerOffStar.intensityAt(x, y * 1.05f), WithinAbs(0.0, 0.01));
        REQUIRE(crtPowerOffStar.intensityAt(x, y * 0.5f) > 0.0f);
    }
}
