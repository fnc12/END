#pragma once

// Trigger sets in the canonical text form, shared by the EndTriggers tests.

#include <string>
#include <string_view>

namespace end_triggers_tests {

    // The example of END-TRIGGERS-DESIGN.md 6.1, as the design shows it.
    inline constexpr std::string_view designExample = R"(etg 1

category "Oil"

variable integer TensionPoints = 0
variable integer TensionLevel = 0

trigger "Strait fighting" category "Oil" {
  // A ship or another object dies in the strait: tension rises.
  events {
    object.did_die()
  }
  conditions {
    area.contains(area("Strait"), event.object())
    not object.is_structure(event.object())
  }
  actions {
    set TensionPoints = min(1000, TensionPoints + 10)
  }
}

trigger "Oil income" category "Oil" {
  events {
    time.every(5)
  }
  actions {
    set TensionLevel = TensionPoints / 100
    set DepositAmount[object_type("TechOilDerrick")] = 100 + 20 * TensionLevel
    if TensionLevel >= 8 {
      message.all(label("MAP:HormuzCrisis"))
    } else {
      // nothing
    }
  }
}
)";

    // The Strait of Hormuz tension mechanic (END-TRIGGERS-DESIGN.md 13) with the owner's starting
    // numbers for the first playtest: TensionPoints 0..1000, +10 when a unit (KindOf INFANTRY or
    // VEHICLE) dies in the strait, +50 when a structure (KindOf STRUCTURE) dies in the strait or on
    // Kharg, -5 every 10 s, every 5 s each derrick pays 100 + 20 * TensionLevel, the income on
    // screen, a message each time the level reaches 8. One text for these tests and the game's
    // headless test map: scripts/qa/maps/hormuz/hormuz.etg, read from the repository.
    std::string hormuzTension();
}
