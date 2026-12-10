#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include <chrono>

namespace end_editor::client {

    // The preview's playback and camera state, shared by its controls and its renderer: playing or paused, the hidden
    // parts shown, the orbit (yaw, pitch, zoom), the player color, and the selected object's Scale and ColorTint (the
    // model is drawn scaled inside the camera framed for its unscaled size, its lit color multiplied by the tint).
    class PreviewPlayback {
      public:
        bool playing = true;
        bool showHidden = false;
        int pausedFrame = 0;
        float yaw = glm::pi<float>() * 0.75f;
        float pitch = 0.45f;
        float zoom = 1;
        glm::vec4 houseColor{0.16f, 0.38f, 0.95f, 1};
        float scale = 1;
        glm::vec3 tint{1, 1, 1};

        PreviewPlayback();

        // Seconds since the playback was made.
        double now() const;

        // The animation starts again from its first frame.
        void restart();

        // The frame shown now of an animation of `count` frames at `rate` frames a second.
        int frame(int count, int rate) const;

        // Pauses at the frame shown, or plays on from it.
        void toggle(int count, int rate);

      private:
        std::chrono::steady_clock::time_point clockStart;
        double startTime = 0;
    };
}
