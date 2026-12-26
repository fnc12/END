#pragma once

#include "agent/requests/get_help.h"
#include "agent/requests/get_layer.h"
#include "agent/requests/get_map_object.h"
#include "agent/requests/get_map_cameo.h"
#include "agent/requests/get_map_cameos.h"
#include "agent/requests/get_map_objects.h"
#include "agent/requests/get_map_properties.h"
#include "agent/requests/get_map_slot_rules.h"
#include "agent/requests/get_map_snapshot.h"
#include "agent/requests/get_map_strings.h"
#include "agent/requests/get_maps.h"
#include "agent/requests/get_new_map_defaults.h"
#include "agent/requests/get_players.h"
#include "agent/requests/get_polygon_trigger.h"
#include "agent/requests/get_polygon_triggers.h"
#include "agent/requests/get_script.h"
#include "agent/requests/get_scripts.h"
#include "agent/requests/get_selection.h"
#include "agent/requests/get_state.h"
#include "agent/requests/get_templates.h"
#include "agent/requests/get_terrain.h"
#include "agent/requests/get_terrain_point.h"
#include "agent/requests/get_terrain_textures.h"
#include "agent/requests/get_trigger.h"
#include "agent/requests/get_trigger_functions.h"
#include "agent/requests/get_trigger_set.h"
#include "agent/requests/get_triggers.h"
#include "agent/requests/run_command.h"
#include "agent/requests/wait.h"

#include <variant>

namespace end_editor::agent {

    // The agent server's requests as typed values (README "Agent server"). An HTTP request is read
    // once, at the server's boundary (RequestParser), into one of these; the router then answers it.
    // A command is sent as the same tab separated text the clients send (commands.h parses it), so
    // there is no second protocol.
    using Request = std::variant<RunCommand,
                                 Wait,
                                 GetHelp,
                                 GetState,
                                 GetMapObjects,
                                 GetMapObject,
                                 GetSelection,
                                 GetPlayers,
                                 GetLayer,
                                 GetMapProperties,
                                 GetMapSlotRules,
                                 GetMapStrings,
                                 GetTerrain,
                                 GetTerrainPoint,
                                 GetMapSnapshot,
                                 GetPolygonTriggers,
                                 GetPolygonTrigger,
                                 GetScripts,
                                 GetScript,
                                 GetTriggers,
                                 GetTrigger,
                                 GetTriggerSet,
                                 GetTriggerFunctions,
                                 GetMaps,
                                 GetTemplates,
                                 GetTerrainTextures,
                                 GetNewMapDefaults,
                                 GetMapCameos,
                                 GetMapCameo>;
}
