#include "end_online/update_check_user_agent.h"

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace end_online {

    std::string UpdateCheckUserAgent::text(std::string_view version,
                                           std::string_view systemName,
                                           std::string_view architecture) const {
        std::string userAgent = "END/";
        userAgent += version.empty() ? std::string_view("0.0.0") : version;
        userAgent += " (";
        userAgent += systemName;
        userAgent += "; ";
        userAgent += architecture;
        userAgent += ")";
        return userAgent;
    }

    std::string UpdateCheckUserAgent::textForThisBuild(std::string_view version) const {
        return this->text(version, this->systemOfThisBuild(), this->architectureOfThisBuild());
    }

    std::string_view UpdateCheckUserAgent::systemOfThisBuild() const {
#if defined(_WIN32)
        return "Windows";
#elif defined(__APPLE__) && TARGET_OS_IPHONE
        return "iOS";
#elif defined(__APPLE__)
        return "macOS";
#elif defined(__linux__)
        return "Linux";
#else
        return "other";
#endif
    }

    std::string_view UpdateCheckUserAgent::architectureOfThisBuild() const {
#if defined(__x86_64__) || defined(_M_X64)
        return "x86_64";
#elif defined(__i386__) || defined(_M_IX86)
        return "x86";
#elif defined(__aarch64__) || defined(_M_ARM64)
        return "arm64";
#elif defined(__arm__) || defined(_M_ARM)
        return "arm";
#elif defined(__wasm32__)
        return "wasm32";
#else
        return "other";
#endif
    }

}
