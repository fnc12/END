#pragma once

#include "GameNetwork/PlayerTemplateIndexes.h"

#include <map>
#include <string>
#include <variant>
#include <vector>

// PlayerTemplateIndexes for the tests: records every call in `calls` (the name copied) and answers from
// `playerTemplateIndexes` (nothing for a name it does not have). No PlayerTemplateStore.
class PlayerTemplateIndexesMock final : public PlayerTemplateIndexes {
  public:
    struct FindPlayerTemplateIndexCall {
        std::string playerTemplateName;

        bool operator==(const FindPlayerTemplateIndexCall&) const = default;
    };

    using Call = std::variant<FindPlayerTemplateIndexCall>;

    // The calls in the order they were made; the method is const (as the interface's), the record is not.
    mutable std::vector<Call> calls;

    std::map<std::string, Int> playerTemplateIndexes;

    std::optional<Int> findPlayerTemplateIndex(std::string_view playerTemplateName) const override;
};
