/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/TestMapObjectListReport.h"

#include "Common/BuildAssistant.h"
#include "Common/DrawModule.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/Radar.h"
#include "Common/Team.h"
#include "Common/TestMapAnimationReport.h"
#include "Common/TestMapCanMakeName.h"
#include "Common/TestMapListParser.h"
#include "Common/TestMapSoundReport.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "Common/XferCRC.h"
#include "GameClient/ControlBar.h"
#include "GameClient/Drawable.h"
#include "GameClient/Image.h"
#include "GameLogic/ExperienceTracker.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/Module/BodyModule.h"
#include "GameLogic/Module/PhysicsUpdate.h"
#include "GameLogic/Module/ProductionUpdate.h"
#if RTS_ZEROHOUR
#include "GameLogic/Module/RadiusDecalUpdate.h"
#endif
#include "GameLogic/TerrainLogic.h"
#include "GameLogic/Weapon.h"

#include <algorithm>
#include <format>
#include <iostream>
#include <string>
#include <vector>

TestMapObjectListReport::TestMapObjectListReport(const TestMapListParser& testMapListParser,
                                                 const TestMapCanMakeName& testMapCanMakeName,
                                                 const TestMapAnimationReport& testMapAnimationReport) :
    testMapListParser(testMapListParser), testMapCanMakeName(testMapCanMakeName),
    testMapAnimationReport(testMapAnimationReport) {}

std::string_view TestMapObjectListReport::shroudName(const Object& object) const {
    const Player* localPlayer = ThePlayerList ? ThePlayerList->getLocalPlayer() : nullptr;
    if (localPlayer == nullptr) {
        return "-";
    }
    switch (object.getShroudedStatus(localPlayer->getPlayerIndex())) {
        case OBJECTSHROUD_CLEAR:
            return "clear";
        case OBJECTSHROUD_PARTIAL_CLEAR:
            return "partial";
        case OBJECTSHROUD_FOGGED:
            return "fogged";
        case OBJECTSHROUD_SHROUDED:
            return "shrouded";
        default:
            return "invalid";
    }
}

void TestMapObjectListReport::print(std::string_view templateNames) const {
    this->testMapModelCameoReport.print();
    const std::vector<std::string> names = this->testMapListParser.items(templateNames);
    for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
        const std::string_view templateName = object->getTemplate()->getName().str();
        // "*": every object.
        const Bool all = std::find(names.begin(), names.end(), std::string_view("*")) != names.end();
        if (all || std::find(names.begin(), names.end(), templateName) != names.end()) {
            this->printObject(*object);
            this->testMapAnimationReport.printObject(*object);
        }
    }
}

// contained=: whether the object rides in a transport or sits in a building (its
// position is then its container's), for the test of the computer's invasion by sea.
void TestMapObjectListReport::printObject(Object& object) const {
    const Coord3D& position = *object.getPosition();  // never null
    Real waterZ = 0.0f;
    Real groundZ = 0.0f;
    const Bool overWater =
        TheTerrainLogic != nullptr && TheTerrainLogic->isUnderwater(position.x, position.y, &waterZ, &groundZ);
    Player* player = object.getControllingPlayer();
    AsciiString playerName = "-";
    Int playerIndex = -1;
    if (player != nullptr) {
        playerIndex = player->getPlayerIndex();
        playerName = TheNameKeyGenerator->keyToName(player->getPlayerNameKey());
    }
    // The object's own logic CRC (what the game's CRC adds for it) and its exact state, to find the object and the
    // value that differ when two platforms' logic CRCs do.
    XferCRC xferCRC;
    xferCRC.open("TestMapListObject");
    xferCRC.xferSnapshot(&object);
    xferCRC.close();
    Coord3D velocity;
    velocity.zero();
    if (const PhysicsBehavior* physics = object.getPhysics()) {
        velocity = *physics->getVelocity();
    }
    // radar=: whether the object shows on the radar (minimap) at all, by the rule
    // Radar::addObject applies to its radar priority (headless, the radar itself is a dummy); health=, max_health=: its body's.
    // radius=: its geometry's bounding circle radius, where a weapon's range is measured
    // from (Weapon::isWithinAttackRange, FROM_BOUNDINGSPHERE_2D).
    const BodyModuleInterface* body = object.getBodyModule();
    // team=: the team the object is on (a computer player's script team, e.g. the
    // ship invasion of scripts/qa/maps/shipyard/ai_additions.py, or the player's own team).
    const Team* team = object.getTeam();
    // veterancy=, experience=: its rank (0 regular .. 3 heroic) and experience points
    // (ExperienceTracker), and whether it can gain any (trainable=, IsTrainable); for the owner's playtest of 15/12/2026,
    // where the ships never ranked up.
    const ExperienceTracker* experienceTracker = object.getExperienceTracker();
    std::cerr << std::format(
        "TEST_MAP list_object id={:d} template={} name='{}' player={:d} player_name='{}' x={:.1f} y={:.1f} z={:.1f}"
        " over_water={} disabled={} underpowered={} contained={} shroud={} radar={} health={:.1f} max_health={:.1f} "
        "radius={:.3f} crc={:08X} exact={:.9g},{:.9g},{:.9g},{:.9g} velocity={:.9g},{:.9g},{:.9g}"
        " team='{}' veterancy={:d} experience={:d} trainable={}\n",
        UnsignedInt(object.getID()),
        object.getTemplate()->getName().str(),
        object.getName().str(),
        playerIndex,
        playerName.str(),
        position.x,
        position.y,
        position.z,
        overWater ? "yes" : "no",
        object.isDisabled() ? "yes" : "no",
        object.isDisabledByType(DISABLED_UNDERPOWERED) ? "yes" : "no",
        object.getContainedBy() != nullptr ? "yes" : "no",
        this->shroudName(object).data(),
        Radar::isPriorityVisible(object.getRadarPriority()) ? "yes" : "no",
        body != nullptr ? body->getHealth() : 0.0f,
        body != nullptr ? body->getMaxHealth() : 0.0f,
        object.getGeometryInfo().getBoundingCircleRadius(),
        xferCRC.getCRC(),
        position.x,
        position.y,
        position.z,
        object.getOrientation(),
        velocity.x,
        velocity.y,
        velocity.z,
        team != nullptr ? team->getName().str() : "-",
        static_cast<Int>(object.getVeterancyLevel()),
        experienceTracker != nullptr ? experienceTracker->getCurrentExperience() : 0,
        experienceTracker != nullptr && experienceTracker->isTrainable() ? "yes" : "no");
#if RTS_ZEROHOUR
    // Whether its death is announced to its player as "Unit lost"
    // (Object::isAnnouncedAsLostUnit; the owner's playtest of 15/12/2026: the supply drop's planes).
    std::cerr << std::format("TEST_MAP lost_unit_announced id={:d} template={} {}\n",
                             UnsignedInt(object.getID()),
                             object.getTemplate()->getName().str(),
                             object.isAnnouncedAsLostUnit() ? "yes" : "no");
    // The decal it shows around itself all the time (RadiusDecalUpdate's Decal and DecalRadius; the owner's playtest of
    // 28.12: the hospital's healing radius on the map Corridors), "TEST_MAP radius_decal id=... template=...
    // radius=...": a line only while it shows one.
    static const NameKeyType radiusDecalUpdateKey = NAMEKEY("RadiusDecalUpdate");
    if (const auto* radiusDecalUpdate =
            static_cast<const RadiusDecalUpdate*>(object.findUpdateModule(radiusDecalUpdateKey));
        radiusDecalUpdate != nullptr && radiusDecalUpdate->getShownDecalRadius() > 0.0f) {
        std::cerr << std::format("TEST_MAP radius_decal id={:d} template={} radius={:.1f}\n",
                                 UnsignedInt(object.getID()),
                                 object.getTemplate()->getName().str(),
                                 radiusDecalUpdate->getShownDecalRadius());
    }
    // The damage bonus the map's END triggers gave it (object.set_damage_bonus), "TEST_MAP damage_bonus id=...
    // template=... percent=...": a line only while it has one (a hero map's hero by his level).
    if (const Int damageBonusPercent = object.getTriggerDamageBonusPercent(); damageBonusPercent != 0) {
        std::cerr << std::format("TEST_MAP damage_bonus id={:d} template={} percent={:d}\n",
                                 UnsignedInt(object.getID()),
                                 object.getTemplate()->getName().str(),
                                 damageBonusPercent);
    }
#endif
    // For each weapon that fires a projectile: the projectile's template and its
    // scale, and where the shot starts (Weapon::calcProjectileLaunchPosition, the logic's own computation from the
    // model's launch bone, the turrets as they stand), relative to the object: "TEST_MAP launch ...". Read
    // only. For the battleship's shells, which started inside the hull at the waterline (no launch bone).
    for (Int slot = PRIMARY_WEAPON; slot < WEAPONSLOT_COUNT; ++slot) {
        const WeaponSlotType weaponSlot = static_cast<WeaponSlotType>(slot);
        const Weapon* weapon = object.getWeaponInWeaponSlot(weaponSlot);
        if (weapon == nullptr || weapon->getTemplate()->getProjectileTemplate() == nullptr) {
            continue;
        }
        const ThingTemplate& projectile = *weapon->getTemplate()->getProjectileTemplate();
        // One line per barrel (barrel= of barrels=, the model's numbered launch
        // bones that Weapon::privateFireWeapon steps through), for the battleship's volley of a missile per barrel.
        const Drawable* drawable = object.getDrawable();
        const Int barrels = std::max(1, drawable != nullptr ? drawable->getBarrelCount(weaponSlot) : 0);
        for (Int barrel = 0; barrel < barrels; ++barrel) {
            Matrix3D launchTransform(true);
            Coord3D launchPosition;
            Weapon::calcProjectileLaunchPosition(&object, weaponSlot, barrel, launchTransform, launchPosition);
            std::cerr << std::format(
                "TEST_MAP launch object={:d} template={} slot={:d} weapon={} projectile={} projectile_scale={:.3f}"
                " barrel={:d} barrels={:d} offset={:.1f},{:.1f},{:.1f}\n",
                UnsignedInt(object.getID()),
                object.getTemplate()->getName().str(),
                slot + 1,
                weapon->getName().str(),
                projectile.getName().str(),
                projectile.getAssetScale(),
                barrel + 1,
                barrels,
                launchPosition.x - position.x,
                launchPosition.y - position.y,
                launchPosition.z - position.z);
        }
    }
    // The production queue as the control bar shows it: each entry's unit or upgrade, its
    // price and build time for the owner and its picture (ControlBar::populateBuildQueue shows its button image).
    // The template's draw scale (the size it is drawn at, times its models' bounds),
    // its sight and shroud clearing range, and its select, enter and exit sounds: each audio event's name and whether the
    // game knows that event (AudioManager's events).
    {
        const ThingTemplate& thingTemplate = *object.getTemplate();
        const TestMapSoundReport voiceSelect(thingTemplate.getVoiceSelect());
        const TestMapSoundReport soundEnter(thingTemplate.getSoundEnter());
        const TestMapSoundReport soundExit(thingTemplate.getSoundExit());
        // house_color=: each Draw module, by its tag, and whether its models take the
        // owner's colour when the owner is set or changes (W3DModelDraw's OkToChangeModelColor), "tag:yes,tag:no".
        AsciiString houseColor;
        const ModuleInfo& drawModuleInfo = thingTemplate.getDrawModuleInfo();
        for (Int index = 0; index < drawModuleInfo.getCount(); ++index) {
            const ModuleData* moduleData = drawModuleInfo.getNthData(index);
            if (houseColor.isNotEmpty()) {
                houseColor.concat(',');
            }
            houseColor.concat(drawModuleInfo.getNthTag(index).str());
            houseColor.concat(moduleData != nullptr && moduleData->isOkToChangeModelColor() ? ":yes" : ":no");
        }
        // weapons=: the object's weapon in each slot (slot:name:range, "-" for none).
        // range: the weapon's AttackRange as its template has it, without bonuses (owner, 07/12/2026: the battleship's
        // range is 1.5 times the Tomahawk's; the check reads both from the game).
        AsciiString weapons;
        for (Int slot = PRIMARY_WEAPON; slot < WEAPONSLOT_COUNT; ++slot) {
            const Weapon* weapon = object.getWeaponInWeaponSlot(static_cast<WeaponSlotType>(slot));
            if (weapon == nullptr) {
                continue;
            }
            if (weapons.isNotEmpty()) {
                weapons.concat(',');
            }
            AsciiString entry;
            entry.format("%d:%s:%.1f",
                         slot + 1,
                         weapon->getName().str(),
                         weapon->getTemplate()->getUnmodifiedAttackRange());
            weapons.concat(entry);
        }
        // button_image=, portrait=: the template's pictures (a ModelCameo's name when
        // drawn from models: TEST_MAP model_cameo lines); draw_models=: each Draw module's model in its normal state,
        // "tag:model,..." (the house colour accessory's module among them).
        AsciiString drawModels;
        for (Int index = 0; index < drawModuleInfo.getCount(); ++index) {
            if (drawModels.isNotEmpty()) {
                drawModels.concat(',');
            }
            drawModels.concat(drawModuleInfo.getNthTag(index).str());
            drawModels.concat(':');
            const ModuleData* moduleData = drawModuleInfo.getNthData(index);
            const AsciiString model =
                moduleData != nullptr ? moduleData->getNormalModelName() : AsciiString::TheEmptyString;
            drawModels.concat(model.isEmpty() ? "-" : model.str());
        }
        const Image* buttonImage = thingTemplate.getButtonImage();
        const Image* portrait = thingTemplate.getSelectedPortraitImage();
        std::cerr << std::format(
            "TEST_MAP list_template object={:d} template={} scale={:.3f} vision={:.1f} shroud_clearing={:.1f}"
            " voice_select={} voice_select_event={} sound_enter={} sound_enter_event={} sound_exit={} "
            "sound_exit_event={}"
            " house_color={} weapons={} button_image={} portrait={} draw_models={}\n",
            UnsignedInt(object.getID()),
            thingTemplate.getName().str(),
            thingTemplate.getAssetScale(),
            thingTemplate.friend_calcVisionRange(),
            thingTemplate.friend_calcShroudClearingRange(),
            voiceSelect.name().data(),
            voiceSelect.known().data(),
            soundEnter.name().data(),
            soundEnter.known().data(),
            soundExit.name().data(),
            soundExit.known().data(),
            houseColor.isEmpty() ? "-" : houseColor.str(),
            weapons.isEmpty() ? "-" : weapons.str(),
            buttonImage != nullptr ? buttonImage->getName().str() : "none",
            portrait != nullptr ? portrait->getName().str() : "none",
            drawModels.isEmpty() ? "-" : drawModels.str());
    }
    this->testMapTemplateTextReport.print(UnsignedInt(object.getID()), *object.getTemplate(), TRUE);
    if (const ProductionUpdateInterface* production = object.getProductionUpdateInterface()) {
        for (const ProductionEntry* entry = production->firstProduction(); entry != nullptr;
             entry = production->nextProduction(entry)) {
            // An upgrade researched here: the queue shows the upgrade's own ButtonImage (ControlBar::populateBuildQueue).
            // The entry's unit and upgrade share one pointer (a union): its production type says which one it holds.
            const UpgradeTemplate* upgradeTemplate =
                entry->getProductionType() == PRODUCTION_UPGRADE ? entry->getProductionUpgrade() : nullptr;
            if (upgradeTemplate != nullptr) {
                const Image* upgradeImage = upgradeTemplate->getButtonImage();
                const std::string upgradeLine = std::format(
                    "TEST_MAP list_production object={} upgrade={} cost={} frames={} image={} percent={:.1f}\n",
                    UnsignedInt(object.getID()),
                    upgradeTemplate->getUpgradeName().str(),
                    upgradeTemplate->calcCostToBuild(player),
                    upgradeTemplate->calcTimeToBuild(player),
                    upgradeImage != nullptr ? upgradeImage->getName().str() : "none",
                    entry->getPercentComplete());
                std::cerr << upgradeLine;
                continue;
            }
            const ThingTemplate* unit = entry->getProductionObject();
            if (unit == nullptr) {
                continue;
            }
            const Image* image = unit->getButtonImage();
            std::cerr << std::format(
                "TEST_MAP list_production object={:d} builds={} cost={:d} frames={:d} image={} percent={:.1f}\n",
                UnsignedInt(object.getID()),
                unit->getName().str(),
                unit->calcCostToBuild(player),
                unit->calcTimeToBuild(player),
                image != nullptr ? image->getName().str() : "none",
                entry->getPercentComplete());
        }
    }
    if (TheControlBar == nullptr) {
        return;
    }
    const CommandSet* commandSet = TheControlBar->findCommandSet(object.getCommandSetString());
    for (Int slot = 0; commandSet != nullptr && slot < MAX_COMMANDS_PER_SET; ++slot) {
        const CommandButton* button = commandSet->getCommandButton(slot);
        if (button == nullptr || button->getCommandType() != GUI_COMMAND_UNIT_BUILD) {
            continue;
        }
        const ThingTemplate* unit = button->getThingTemplate();
        if (unit == nullptr) {
            continue;
        }
        const Bool prerequisites = player != nullptr && player->canBuild(unit);
        const CanMakeType canMake = TheBuildAssistant->canMakeUnit(&object, unit);
        // image=: the button's picture (none when the control bar has none to show).
        const Image* buttonImage = button->getButtonImage();
        std::cerr << std::format(
            "TEST_MAP list_button object={:d} slot={:d} button={} builds={} prerequisites={} can_make={} image={}\n",
            UnsignedInt(object.getID()),
            slot + 1,
            button->getName().str(),
            unit->getName().str(),
            prerequisites ? "yes" : "no",
            this->testMapCanMakeName.nameOf(canMake).data(),
            buttonImage != nullptr ? buttonImage->getName().str() : "none");
    }
}
