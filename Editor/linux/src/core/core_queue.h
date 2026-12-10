#pragma once

#include "core/core_library.h"
#include "core/store_changes.h"
#include "core/store_reader.h"
#include "model/map_edit_state.h"
#include "model/preview_model.h"
#include "storage.h"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>

namespace end_editor::client {

    // The core's own thread. Every call of the core's C ABI runs on it: the core is not thread safe, and its work
    // (a map written into the store a slice per update, a model read from the archives) must not stop the UI. The
    // store is read there too, with a connection of its own, and only what changed goes to the UI thread (through
    // `publish`, called on the core's thread). Without a thread (`background` false: the headless checks)
    // everything runs at once on the caller's thread.
    class CoreQueue {
      public:
        using Publish = std::function<void(StoreChanges)>;

        using Answer = std::function<void(std::string)>;

        CoreQueue(CoreLibrary& coreLibrary, StoreReader& storeReader, Publish publish, bool background);

        CoreQueue(const CoreQueue&) = delete;

        CoreQueue& operator=(const CoreQueue&) = delete;

        // Ends the thread after what was posted; then the core can be shut down.
        ~CoreQueue();

        // Sends a command; `answer` gets end_editor_send's result on the core's thread (the caller hops to its
        // own), after the store read that follows the command's work.
        void send(std::string command, Answer answer = {});

        // The client's tick (every 100 ms): the core's update and a store read, unless queued work already runs
        // update after update.
        void poll();

        // While the agent server is on (END_EDITOR_AGENT), the core's thread is also ticked every 20 ms by itself:
        // the server is served inside end_editor_update(), and the UI's timer waits while the UI is busy.
        void startAgentTicks();

        // Runs the queued work to its end and reads the store (headless use).
        void drain();

      private:
        void post(std::function<void()> work);

        void run();

        void tick(bool forceRead);

        StoreChanges read();

        void readMap(StoreChanges& storeChanges);

        void readPreview(StoreChanges& storeChanges);

        CoreLibrary& coreLibrary;
        StoreReader& storeReader;
        Publish publish;
        bool background = true;
        std::mutex mutex;
        std::condition_variable wake;
        std::deque<std::function<void()>> works;
        bool stopping = false;
        bool agentTicks = false;
        std::thread thread;

        // Everything below is used on the core's thread only.
        bool continuing = false;
        std::chrono::steady_clock::time_point lastRead{};
        std::optional<StatusRow> statusRow;
        std::int64_t mapRevision = -1;
        std::int64_t mapModelRevision = -1;
        std::int64_t lastMapTexture = 0;
        std::int64_t lastMapModel = 0;
        MapEditState mapEditState;
        double mapProgress = -1;
        std::string mapProgressMessage;
        std::int64_t editorRevision = -1;
        std::int64_t selectionRevision = -1;
        int draftCount = -1;
        std::int64_t playRevision = -1;
        std::int64_t textureUsageRevision = -2;
        // The trigger tables as last read: the map row's trigger revision, the last Apply's serial, whether the map was
        // ready.
        std::int64_t triggerRevision = -2;
        std::int64_t triggerApplySerial = -2;
        bool triggersOfReadyMap = false;
        std::int64_t modelRevision = -1;
        bool geometryRequested = false;
        PreviewModel previewModel;
    };
}
