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

#include "Common/TestMapGameStateReport.h"

#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/Science.h"
#include "Common/ScoreKeeper.h"
#include "Common/SpecialPower.h"
#include "Common/ThingTemplate.h"
#include "GameClient/Drawable.h"
#include "GameClient/GameClient.h"
#include "GameClient/GameText.h"
#include "GameClient/InGameUI.h"
#if RTS_ZEROHOUR
#include "GameLogic/LiveDepositTable.h"
#endif

#include <format>
#include <iostream>
#include <map>
#include <utility>

std::string TestMapGameStateReport::boughtPowers(const Player& player) const {
    std::string powers;
    // Every science of the game (a report after the game, so the list the WorldBuilder uses is fine here).
    for (const AsciiString& scienceName: TheScienceStore->friend_getScienceNames()) {
        const ScienceType science = TheScienceStore->getScienceFromInternalName(scienceName);
        if (!player.hasScience(science) || TheScienceStore->getSciencePurchaseCost(science) == 0) {
            continue;
        }
        if (!powers.empty()) {
            powers += ';';
        }
        powers += scienceName.str();
    }
    if (powers.empty()) {
        return "-";
    }
    return powers;
}

void TestMapGameStateReport::print() const {
    for (Int i = 0; ThePlayerList && i < ThePlayerList->getPlayerCount(); ++i) {
        Player* player = ThePlayerList->getNthPlayer(i);
        std::cerr << std::format("TEST_MAP player index={:d} name='{}' money={:d} earned={:d}\n",
                                 i,
                                 TheNameKeyGenerator->keyToName(player->getPlayerNameKey()).str(),
                                 player->getMoney()->countMoney(),
                                 player->getScoreKeeper()->getTotalMoneyEarned());
        // What the score counts as built and spent (what the score screen shows).
        ScoreKeeper* scoreKeeper = player->getScoreKeeper();
        std::cerr << std::format("TEST_MAP score index={:d} units_built={:d} buildings_built={:d} money_spent={:d}\n",
                                 i,
                                 scoreKeeper->getTotalUnitsBuilt(),
                                 scoreKeeper->getTotalBuildingsBuilt(),
                                 scoreKeeper->getTotalMoneySpent());
        // The general's: rank, the points left and the general's powers the player has that cost points (bought).
        std::cerr << std::format("TEST_MAP general index={:d} rank={:d} general_points={:d} powers={}\n",
                                 i,
                                 player->getRankLevel(),
                                 player->getSciencePurchasePoints(),
                                 this->boughtPowers(*player));
        // The general's experience: the level (the rank), the skill points of the kills, the points of this level
        // and of the next (none at the last: -1), of the game's Rank.ini or of the map's INI.
        const Int nextLevelPoints = player->getSkillPointsLevelUp();
        std::cerr << std::format("TEST_MAP general_level index={:d} level={:d} experience={:d} level_points={:d} "
                                 "next_level_points={:d}\n",
                                 i,
                                 player->getRankLevel(),
                                 player->getSkillPoints(),
                                 player->getSkillPointsLevelDown(),
                                 nextLevelPoints == INT_MAX ? -1 : nextLevelPoints);
    }

    // By object type: the number of drawables and the tint (the drawables' template's).
    std::map<AsciiString, std::pair<Int, RGBColor>> tintedDrawables;
    for (Drawable* drawable = TheGameClient->firstDrawable(); drawable; drawable = drawable->getNextDrawable()) {
        if (const RGBColor* tint = drawable->getTemplate()->getColorTint()) {
            std::pair<Int, RGBColor>& entry = tintedDrawables[drawable->getTemplate()->getName()];
            ++entry.first;
            entry.second = *tint;
        }
    }
    for (const auto& [objectType, drawables]: tintedDrawables) {
        std::cerr << std::format("TEST_MAP color_tint object={} drawables={:d} R={:.3f} G={:.3f} B={:.3f}\n",
                                 objectType.str(),
                                 drawables.first,
                                 drawables.second.red,
                                 drawables.second.green,
                                 drawables.second.blue);
    }

#if RTS_ZEROHOUR
    TheInGameUI->forEachIncomeDisplay(
        [](const AsciiString& objectType, const UnicodeString& text, Int income, void* /*userData*/) {
            AsciiString label;
            label.translate(text);
            std::cerr << std::format("TEST_MAP oil_income_display type='{}' text='{}' income={:d}\n",
                                     objectType.str(),
                                     label.str(),
                                     income);
        },
        nullptr);

    // The superweapon countdowns at the top right, each player's: the power, the object,
    // whether the power has a public timer (PublicTimer) and whether the label the line shows (GUI:<power>) is found in the
    // strings. A Ranger given to the computer by a script at frame 0 showed "MISSING: 'GUI:SpecialAbilityRangerCaptureBuilding'".
    for (Int playerIndex = 0; ThePlayerList != nullptr && playerIndex < ThePlayerList->getPlayerCount();
         ++playerIndex) {
        for (const auto& [powerName, superweapons]: TheInGameUI->getSuperweapons(playerIndex)) {
            for (const SuperweaponInfo* superweapon: superweapons) {
                const SpecialPowerTemplate* powerTemplate = superweapon->getSpecialPowerTemplate();
                AsciiString label;
                label.format("GUI:%s", powerName.str());  // as InGameUI draws it
                Bool exists = FALSE;
                TheGameText->fetch(label, &exists);
                std::cerr << std::format(
                    "TEST_MAP superweapon_timer player={:d} power={} object={:d} public_timer={} label={} found={}\n",
                    playerIndex,
                    powerName.str(),
                    UnsignedInt(superweapon->m_id),
                    powerTemplate->hasPublicTimer() ? "yes" : "no",
                    label.str(),
                    exists ? "yes" : "no");
            }
        }
    }

    // The live deposit table: what each type pays now and its INI amount.
    for (const LiveDepositEntry& liveDepositEntry: TheLiveDepositTable->entries()) {
        std::cerr << std::format("TEST_MAP deposit_amount type={} amount={:d} ini={:d}\n",
                                 liveDepositEntry.thingTemplate.get().getName().str(),
                                 liveDepositEntry.amount,
                                 liveDepositEntry.iniAmount);
    }
#endif
}
