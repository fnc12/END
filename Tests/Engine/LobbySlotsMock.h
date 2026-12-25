#pragma once

#include "GameNetwork/LobbySlots.h"

#include <array>
#include <variant>
#include <vector>

// LobbySlots for the tests: records every call in `calls` (the arguments copied). The getters answer with the public
// per-slot fields, the setters write them (and nothing else: no GameSlot rule empties a slot here). No GameInfo.
class LobbySlotsMock final : public LobbySlots {
  public:
    struct GetStateCall {
        Int slotIndex = 0;

        bool operator==(const GetStateCall&) const = default;
    };

    struct SetStateCall {
        Int slotIndex = 0;
        SlotState slotState = SLOT_OPEN;

        bool operator==(const SetStateCall&) const = default;
    };

    struct GetPlayerTemplateCall {
        Int slotIndex = 0;

        bool operator==(const GetPlayerTemplateCall&) const = default;
    };

    struct SetPlayerTemplateCall {
        Int slotIndex = 0;
        Int playerTemplate = 0;

        bool operator==(const SetPlayerTemplateCall&) const = default;
    };

    struct GetTeamNumberCall {
        Int slotIndex = 0;

        bool operator==(const GetTeamNumberCall&) const = default;
    };

    struct SetTeamNumberCall {
        Int slotIndex = 0;
        Int teamNumber = 0;

        bool operator==(const SetTeamNumberCall&) const = default;
    };

    struct GetStartPositionCall {
        Int slotIndex = 0;

        bool operator==(const GetStartPositionCall&) const = default;
    };

    struct SetStartPositionCall {
        Int slotIndex = 0;
        Int startPosition = 0;

        bool operator==(const SetStartPositionCall&) const = default;
    };

    struct HasDedicatedHostCall {
        bool operator==(const HasDedicatedHostCall&) const = default;
    };

    using Call = std::variant<GetStateCall,
                              SetStateCall,
                              GetPlayerTemplateCall,
                              SetPlayerTemplateCall,
                              GetTeamNumberCall,
                              SetTeamNumberCall,
                              GetStartPositionCall,
                              SetStartPositionCall,
                              HasDedicatedHostCall>;

    // The calls in the order they were made; the getters are const (as the interface's), the record is not.
    mutable std::vector<Call> calls;

    // The slots: all closed, random faction, no team, random start position, unless a test says otherwise.
    std::array<SlotState, MAX_SLOTS> states{SLOT_CLOSED,
                                            SLOT_CLOSED,
                                            SLOT_CLOSED,
                                            SLOT_CLOSED,
                                            SLOT_CLOSED,
                                            SLOT_CLOSED,
                                            SLOT_CLOSED,
                                            SLOT_CLOSED};
    std::array<Int, MAX_SLOTS> playerTemplates{-1, -1, -1, -1, -1, -1, -1, -1};
    std::array<Int, MAX_SLOTS> teamNumbers{-1, -1, -1, -1, -1, -1, -1, -1};
    std::array<Int, MAX_SLOTS> startPositions{-1, -1, -1, -1, -1, -1, -1, -1};
    Bool dedicatedHost = FALSE;

    SlotState getState(Int slotIndex) const override;
    void setState(Int slotIndex, SlotState slotState) override;
    Int getPlayerTemplate(Int slotIndex) const override;
    void setPlayerTemplate(Int slotIndex, Int playerTemplate) override;
    Int getTeamNumber(Int slotIndex) const override;
    void setTeamNumber(Int slotIndex, Int teamNumber) override;
    Int getStartPosition(Int slotIndex) const override;
    void setStartPosition(Int slotIndex, Int startPosition) override;
    Bool hasDedicatedHost() const override;
};
