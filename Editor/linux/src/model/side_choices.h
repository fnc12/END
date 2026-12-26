#pragma once

#include <string>
#include <vector>

namespace end_editor::client {

    class EditorModel;

    // The sides the side drop-downs offer (MapSideFilter, ObjectForSideChoice): the game's playable factions' sides,
    // then the other sides the map's objects are for (objectForSide), each once.
    class SideChoices {
      public:
        explicit SideChoices(const EditorModel& editorModel);

        std::vector<std::string> sides() const;

      private:
        const EditorModel& editorModel;
    };
}
