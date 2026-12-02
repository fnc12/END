#pragma once

namespace end_editor::agent {

    // What an answer waits for: nothing (202 at once), the work in the foreground (queued commands,
    // a map being opened; the map's models may still load) or all of it, the map's models too.
    enum class Until {
        none,
        work,
        models,
    };
}
