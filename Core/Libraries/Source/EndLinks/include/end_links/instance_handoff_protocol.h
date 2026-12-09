#pragma once

#include <cstddef>
#include <string_view>

namespace end_links {

    // The handoff's words (InstanceHandoffServer, InstanceHandoffClient).
    struct InstanceHandoffProtocol {
        static constexpr std::string_view requestPrefix{"END-LINK 1 "};

        static constexpr std::string_view answer{"END-OK\n"};

        static constexpr std::size_t maximumRequestSize = 1024;
    };

}
