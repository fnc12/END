#pragma once

// Trigger sets in the canonical text form, shared by the EndTriggers tests.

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

    // The Strait of Hormuz tension mechanic (END-TRIGGERS-DESIGN.md 13) with the playtest's
    // starting numbers: TensionPoints 0..1000, +10 when an object dies in the strait, +50 when a
    // structure dies in the strait or on Kharg, -5 every 10 s, every 5 s each derrick pays
    // 100 + 20 * TensionLevel, the income on screen, a message each time the level reaches 8.
    inline constexpr std::string_view hormuzTension = R"(etg 1

// Strait of Hormuz: fighting in the strait raises the tension, the tension raises the oil price.
category "Tension"
category "Oil"

variable integer TensionPoints = 0
variable integer TensionLevel = 0

trigger "Show the income" category "Oil" {
  // The income of every derrick, on screen for the whole game.
  events {
    map.init()
  }
  actions {
    oil.show_income(object_type("TechOilDerrick"), label("MAP:HormuzOilIncome"))
  }
}

trigger "Fighting in the strait" category "Tension" {
  // An object dies in the strait: tension rises.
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

trigger "Structures lost" category "Tension" {
  // A structure dies in the strait or on Kharg Island.
  events {
    object.did_die()
  }
  conditions {
    object.is_structure(event.object())
    area.contains(area("Strait"), event.object()) or area.contains(area("Kharg"), event.object())
  }
  actions {
    set TensionPoints = min(1000, TensionPoints + 50)
  }
}

trigger "Calm" category "Tension" {
  // Quiet water: tension falls slowly.
  events {
    time.every(10)
  }
  actions {
    set TensionPoints = max(0, TensionPoints - 5)
  }
}

trigger "Oil price" category "Oil" {
  // Fighting makes oil expensive: one price per barrel for every derrick.
  events {
    time.every(5)
  }
  actions {
    set TensionLevel = TensionPoints / 100
    set DepositAmount[object_type("TechOilDerrick")] = 100 + 20 * TensionLevel
    if TensionLevel < 8 {
      // Below the crisis level again: the next crossing is announced.
      trigger.enable(trigger("Crisis"), true)
    }
  }
}

trigger "Crisis" category "Tension" {
  // Shown once each time the level reaches 8.
  events {
    time.every(5)
  }
  conditions {
    TensionLevel >= 8
  }
  actions {
    message.all(label("MAP:HormuzCrisis"))
    trigger.enable(trigger("Crisis"), false)
  }
}
)";
}
