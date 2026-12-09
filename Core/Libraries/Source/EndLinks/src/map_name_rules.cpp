#include "end_links/map_name_rules.h"

namespace end_links {

    namespace {

        constexpr std::size_t maximumNameLength = 64;

        constexpr std::string_view mapExtension{".endmap"};

        bool isLowercaseLetterOrDigit(char character) {
            return (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9');
        }

        bool isLetterOrDigit(char character) {
            return isLowercaseLetterOrDigit(character) || (character >= 'A' && character <= 'Z');
        }

    }

    bool MapNameRules::isName(std::string_view name) const {
        if (name.empty() || name.size() > maximumNameLength || !isLowercaseLetterOrDigit(name.front())) {
            return false;
        }
        for (const char character: name) {
            if (!isLowercaseLetterOrDigit(character) && character != '-' && character != '_') {
                return false;
            }
        }
        return true;
    }

    bool MapNameRules::isInstallName(std::string_view installName) const {
        if (installName.empty() || installName.size() > maximumNameLength || !isLetterOrDigit(installName.front())) {
            return false;
        }
        if (installName.back() == ' ' || installName.back() == '.' || installName.find("..") != std::string_view::npos) {
            return false;
        }
        for (const char character: installName) {
            constexpr std::string_view others{" -_'()."};
            if (!isLetterOrDigit(character) && others.find(character) == std::string_view::npos) {
                return false;
            }
        }
        return true;
    }

    bool MapNameRules::isFileName(std::string_view fileName) const {
        if (fileName.size() <= mapExtension.size() || !fileName.ends_with(mapExtension)) {
            return false;
        }
        return this->isName(fileName.substr(0, fileName.size() - mapExtension.size()));
    }

    bool MapNameRules::isSha256(std::string_view sha256) const {
        if (sha256.size() != 64) {
            return false;
        }
        for (const char character: sha256) {
            if (!((character >= '0' && character <= '9') || (character >= 'a' && character <= 'f'))) {
                return false;
            }
        }
        return true;
    }

}
