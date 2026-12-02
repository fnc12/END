#pragma once

namespace end_editor::agent {

    // An HTTP request's method, as far as the agent server tells them apart.
    enum class Method {
        get,
        post,
        other,
    };
}
