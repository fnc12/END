#pragma once

namespace end_editor::client {

    // The system's light or dark preference (the freedesktop appearance setting: 0 no preference, 1 dark, 2 light).
    enum class ColorScheme {
        noPreference,
        dark,
        light,
    };
}
