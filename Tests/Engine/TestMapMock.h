#pragma once

#include "Common/TestMap.h"

#include <string>
#include <string_view>
#include <variant>
#include <vector>

// TestMap for the tests: records every call in `calls` (the arguments copied) and answers with the values of its
// public fields. No map is started, no engine is touched.
class TestMapMock final : public TestMap {
  public:
    struct IsRequestedCall {
        bool operator==(const IsRequestedCall&) const = default;
    };

    struct IsTestPlayCall {
        bool operator==(const IsTestPlayCall&) const = default;
    };

    struct RunHeadlessCall {
        bool operator==(const RunHeadlessCall&) const = default;
    };

    struct StartQueuedCall {
        bool operator==(const StartQueuedCall&) const = default;
    };

    struct UpdateOrdersCall {
        bool operator==(const UpdateOrdersCall&) const = default;
    };

    struct NoteStartPositionObjectCall {
        const Team* team = nullptr;

        bool operator==(const NoteStartPositionObjectCall&) const = default;
    };

    struct NoteStartingCameraCall {
        std::string waypointName;

        bool operator==(const NoteStartingCameraCall&) const = default;
    };

    struct NoteObjectDiedCall {
        const Object* object = nullptr;
        const DamageInfo* damageInfo = nullptr;

        bool operator==(const NoteObjectDiedCall&) const = default;
    };

    struct NoteObjectContentsCall {
        UnsignedInt count = 0;

        bool operator==(const NoteObjectContentsCall&) const = default;
    };

    struct NoteObjectContentsRefusedCall {
        const Object* containerObject = nullptr;
        std::string reason;

        bool operator==(const NoteObjectContentsRefusedCall&) const = default;
    };

    using Call = std::variant<IsRequestedCall,
                              IsTestPlayCall,
                              RunHeadlessCall,
                              StartQueuedCall,
                              UpdateOrdersCall,
                              NoteStartPositionObjectCall,
                              NoteStartingCameraCall,
                              NoteObjectDiedCall,
                              NoteObjectContentsCall,
                              NoteObjectContentsRefusedCall>;

    // The calls in the order they were made; the const methods (as the interface's) record too.
    mutable std::vector<Call> calls;

    // What the methods answer.
    Bool isRequestedResult = FALSE;
    Bool isTestPlayResult = FALSE;
    Int runHeadlessResult = 0;

    Bool isRequested() const override;
    Bool isTestPlay() const override;
    Int runHeadless() override;
    void startQueued() override;
    void updateOrders() override;
    void noteStartPositionObject(const Team* team) override;
    void noteStartingCamera(std::string_view waypointName) override;
    void noteObjectDied(const Object& object, const DamageInfo& damageInfo) override;
    void noteObjectContents(UnsignedInt count) override;
    void noteObjectContentsRefused(const Object& containerObject, std::string_view reason) override;
};
