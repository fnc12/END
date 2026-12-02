/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

// GeneralsX @feature fnc12 02/12/2026 The engine's implementations of the END trigger functions (see
// EndTriggerFunctions.h).

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/EndTriggerFunctions.h"

#include "Common/GlobalData.h"
#include "Common/NameKeyGenerator.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "GameClient/GameText.h"
#include "GameClient/InGameUI.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/LiveDepositTable.h"
#include "GameLogic/Object.h"
#include "GameLogic/PolygonTrigger.h"
#include "GameNetwork/GameInfo.h"

#include "end_map/utf8_text.h"
#include "end_triggers/function_table.h"

#include <array>
#include <utility>

EndTriggerFunctions::EndTriggerFunctions()
{
	const etg::FunctionTable &functionTable = etg::builtInFunctionTable();
	const std::span<const etg::FunctionEntry> functionEntries = functionTable.functions();
	this->implementations.assign(functionEntries.size(), nullptr);
	this->linkImplementations.assign(functionEntries.size(), nullptr);
	const std::array<std::pair<std::string_view, Implementation>, 8> namedImplementations{{
		{"area.contains", &EndTriggerFunctions::areaContains},
		{"unit.is_structure", &EndTriggerFunctions::unitIsStructure},
		{"start_player", &EndTriggerFunctions::startPlayer},
		{"player", &EndTriggerFunctions::player},
		{"oil.set_income", &EndTriggerFunctions::setOilIncome},
		{"oil.show_income", &EndTriggerFunctions::showOilIncome},
		{"oil.hide_income", &EndTriggerFunctions::hideOilIncome},
		{"message.all", &EndTriggerFunctions::messageToAll},
	}};
	const std::array<std::pair<std::string_view, LinkImplementation>, 4> namedLinkImplementations{{
		{"area", &EndTriggerFunctions::linkArea},
		{"unit_type", &EndTriggerFunctions::linkUnitType},
		{"start_player", &EndTriggerFunctions::linkStartPlayer},
		{"player", &EndTriggerFunctions::linkPlayer},
	}};
	for (std::size_t index = 0; index < functionEntries.size(); ++index)
	{
		const etg::FunctionEntry &functionEntry = functionEntries[index];
		if (functionEntry.builtin != etg::Builtin::none)
			continue;
		bool found = false;
		for (const auto &[id, implementation] : namedImplementations)
		{
			if (id == functionEntry.id)
			{
				this->implementations.at(index) = implementation;
				found = true;
			}
		}
		for (const auto &[id, linkImplementation] : namedLinkImplementations)
		{
			if (id == functionEntry.id)
			{
				this->linkImplementations.at(index) = linkImplementation;
				found = true;
			}
		}
		// An event is raised by the engine (unit.dies: Object::onDie), not called.
		if (functionEntry.functionKind == etg::FunctionKind::event && functionEntry.id == "unit.dies")
			found = true;
		if (!found)
		{
			if (!this->missingIds.empty())
				this->missingIds += ',';
			this->missingIds += functionEntry.id;
		}
	}
	const std::span<const etg::PredefinedVariableEntry> predefinedVariables = functionTable.predefinedVariables();
	for (std::size_t index = 0; index < predefinedVariables.size(); ++index)
	{
		if (predefinedVariables[index].name == "DepositAmount")
			this->depositAmountIndex = index;
	}
	if (!this->depositAmountIndex)
	{
		if (!this->missingIds.empty())
			this->missingIds += ',';
		this->missingIds += "DepositAmount";
	}
	DEBUG_ASSERTCRASH(this->missingIds.empty(), ("EndTriggerFunctions - no implementation of %s", this->missingIds.c_str()));
}

void EndTriggerFunctions::clear()
{
	this->linkedAreas.clear();
	this->linkedUnitTypes.clear();
}

const std::string &EndTriggerFunctions::missingImplementations() const
{
	return this->missingIds;
}

std::int32_t EndTriggerFunctions::link(const etg::LinkRequest &linkRequest)
{
	const LinkImplementation linkImplementation = this->linkImplementations.at(linkRequest.functionId);
	if (linkImplementation == nullptr)
	{
		DEBUG_CRASH(("EndTriggerFunctions::link - function %d cannot be linked", int(linkRequest.functionId)));
		return 0;
	}
	return (this->*linkImplementation)(linkRequest);
}

std::int32_t EndTriggerFunctions::call(const etg::Program &program, etg::FunctionId functionId, std::span<const std::int32_t> arguments)
{
	const Implementation implementation = this->implementations.at(functionId);
	if (implementation == nullptr)
	{
		DEBUG_CRASH(("EndTriggerFunctions::call - function %d has no implementation", int(functionId)));
		return 0;
	}
	return (this->*implementation)(program, arguments);
}

std::optional<std::int32_t> EndTriggerFunctions::readPredefinedVariable(std::size_t predefinedVariableIndex, std::span<const std::int32_t> keys)
{
	if (predefinedVariableIndex != this->depositAmountIndex || keys.size() != 1)
		return std::nullopt;
	const ThingTemplate *thingTemplate = this->unitTypeOf(keys[0]);
	if (thingTemplate == nullptr)
		return std::nullopt;
	return TheLiveDepositTable->amountOf(*thingTemplate);
}

bool EndTriggerFunctions::writePredefinedVariable(std::size_t predefinedVariableIndex, std::span<const std::int32_t> keys, std::int32_t value)
{
	if (predefinedVariableIndex != this->depositAmountIndex || keys.size() != 1)
		return false;
	const ThingTemplate *thingTemplate = this->unitTypeOf(keys[0]);
	if (thingTemplate == nullptr)
		return false;
	return TheLiveDepositTable->setAmountOf(*thingTemplate, value);
}

const PolygonTrigger *EndTriggerFunctions::findArea(std::string_view name) const
{
	for (const PolygonTrigger *polygonTrigger = PolygonTrigger::getFirstPolygonTrigger(); polygonTrigger != nullptr;
		polygonTrigger = polygonTrigger->getNext())
	{
		if (std::string_view(polygonTrigger->getTriggerName().str()) == name)
			return polygonTrigger;
	}
	return nullptr;
}

const ThingTemplate *EndTriggerFunctions::findUnitType(std::string_view name) const
{
	if (TheThingFactory == nullptr)
		return nullptr;
	for (const ThingTemplate *thingTemplate = TheThingFactory->firstTemplate(); thingTemplate != nullptr;
		thingTemplate = thingTemplate->friend_getNextTemplate())
	{
		if (std::string_view(thingTemplate->getName().str()) == name)
			return thingTemplate;
	}
	return nullptr;
}

std::int32_t EndTriggerFunctions::linkArea(const etg::LinkRequest &linkRequest)
{
	const PolygonTrigger *polygonTrigger = this->findArea(std::get<std::string>(linkRequest.linkArguments.at(0).value));
	if (polygonTrigger == nullptr)
		return 0;
	this->linkedAreas.push_back(*polygonTrigger);
	return static_cast<std::int32_t>(this->linkedAreas.size());
}

std::int32_t EndTriggerFunctions::linkUnitType(const etg::LinkRequest &linkRequest)
{
	const std::string &name = std::get<std::string>(linkRequest.linkArguments.at(0).value);
	if (name.empty())
		return 0;
	const ThingTemplate *thingTemplate = this->findUnitType(name);
	if (thingTemplate == nullptr)
		return -1;
	this->linkedUnitTypes.push_back(*thingTemplate);
	return static_cast<std::int32_t>(this->linkedUnitTypes.size());
}

std::int32_t EndTriggerFunctions::linkStartPlayer(const etg::LinkRequest &linkRequest)
{
	const std::int32_t number = std::get<std::int32_t>(linkRequest.linkArguments.at(0).value);
	const std::array<std::int32_t, 1> arguments{number};
	return this->startPlayer(etg::Program{}, arguments);
}

std::int32_t EndTriggerFunctions::linkPlayer(const etg::LinkRequest &linkRequest)
{
	return this->playerOfSlot(std::get<std::int32_t>(linkRequest.linkArguments.at(0).value) - 1);
}

std::int32_t EndTriggerFunctions::areaContains(const etg::Program &, std::span<const std::int32_t> arguments)
{
	const std::int32_t area = arguments[0];
	if (area < 1 || static_cast<std::size_t>(area) > this->linkedAreas.size())
		return 0;
	const Object *object = TheGameLogic->findObjectByID(static_cast<ObjectID>(arguments[1]));
	if (object == nullptr)
		return 0;
	// Integer coordinates, truncated toward zero (END-TRIGGERS-DESIGN.md 9.2).
	const Coord3D *position = object->getPosition();
	ICoord3D point;
	point.x = static_cast<Int>(position->x);
	point.y = static_cast<Int>(position->y);
	point.z = static_cast<Int>(position->z);
	if (this->linkedAreas.at(static_cast<std::size_t>(area - 1)).get().pointInTrigger(point))
		return 1;
	return 0;
}

std::int32_t EndTriggerFunctions::unitIsStructure(const etg::Program &, std::span<const std::int32_t> arguments)
{
	const Object *object = TheGameLogic->findObjectByID(static_cast<ObjectID>(arguments[0]));
	if (object != nullptr && object->isKindOf(KINDOF_STRUCTURE))
		return 1;
	return 0;
}

std::int32_t EndTriggerFunctions::startPlayer(const etg::Program &, std::span<const std::int32_t> arguments)
{
	// The occupied slot that starts at the position (0-based in the slot), as the map load places
	// the players (GameLogic.cpp, startPositionTeam).
	if (TheGameInfo == nullptr)
		return -1;
	const std::int32_t startPosition = arguments[0] - 1;
	for (Int slotIndex = 0; slotIndex < MAX_SLOTS; ++slotIndex)
	{
		const GameSlot *gameSlot = TheGameInfo->getConstSlot(slotIndex);
		if (gameSlot != nullptr && gameSlot->isOccupied() && gameSlot->getStartPos() == startPosition)
			return this->playerOfSlot(slotIndex);
	}
	return -1;
}

std::int32_t EndTriggerFunctions::player(const etg::Program &, std::span<const std::int32_t> arguments)
{
	return this->playerOfSlot(arguments[0] - 1);
}

std::int32_t EndTriggerFunctions::playerOfSlot(std::int32_t slot) const
{
	if (ThePlayerList == nullptr || TheNameKeyGenerator == nullptr)
		return -1;
	AsciiString playerName;
	playerName.format("player%d", int(slot));	// the slot's player (startNewGame)
	for (Int index = 0; index < ThePlayerList->getPlayerCount(); ++index)
	{
		const Player *candidate = ThePlayerList->getNthPlayer(index);
		if (candidate != nullptr && TheNameKeyGenerator->keyToName(candidate->getPlayerNameKey()) == playerName)
			return candidate->getPlayerIndex();
	}
	return -1;
}

const ThingTemplate *EndTriggerFunctions::unitTypeOf(std::int32_t unitType) const
{
	if (unitType < 1 || static_cast<std::size_t>(unitType) > this->linkedUnitTypes.size())
		return nullptr;
	return &this->linkedUnitTypes.at(static_cast<std::size_t>(unitType - 1)).get();
}

std::string EndTriggerFunctions::unitTypeName(std::int32_t unitType) const
{
	const ThingTemplate *thingTemplate = this->unitTypeOf(unitType);
	if (thingTemplate == nullptr)
		return std::string();
	return thingTemplate->getName().str();
}

std::int32_t EndTriggerFunctions::setOilIncome(const etg::Program &, std::span<const std::int32_t> arguments)
{
	// unit_type("") (0) is every type; a type the table does not have changes nothing, as the legacy
	// OIL_DERRICK_SET_INCOME.
	const std::int32_t unitType = arguments[0];
	if (unitType == 0)
	{
		TheLiveDepositTable->setEveryAmount(arguments[1]);
		return 0;
	}
	if (const ThingTemplate *thingTemplate = this->unitTypeOf(unitType))
		TheLiveDepositTable->setAmountOf(*thingTemplate, arguments[1]);
	return 0;
}

std::int32_t EndTriggerFunctions::showOilIncome(const etg::Program &program, std::span<const std::int32_t> arguments)
{
	if (TheInGameUI != nullptr)
		TheInGameUI->addIncomeDisplay(AsciiString(this->unitTypeName(arguments[0]).c_str()), this->text(program, arguments[1]));
	return 0;
}

std::int32_t EndTriggerFunctions::hideOilIncome(const etg::Program &, std::span<const std::int32_t> arguments)
{
	if (TheInGameUI != nullptr)
		TheInGameUI->removeIncomeDisplay(AsciiString(this->unitTypeName(arguments[0]).c_str()));
	return 0;
}

std::int32_t EndTriggerFunctions::messageToAll(const etg::Program &program, std::span<const std::int32_t> arguments)
{
	const UnicodeString message = this->text(program, arguments[0]);
	if (TheGlobalData != nullptr && TheGlobalData->m_headless)
	{
		AsciiString line;
		line.translate(message);
		fprintf(stderr, "TEST_MAP trigger_message frame=%u text='%s'\n", TheGameLogic->getFrame(), line.str());
	}
	if (TheInGameUI != nullptr)
		TheInGameUI->messageNoFormat(message);
	return 0;
}

UnicodeString EndTriggerFunctions::text(const etg::Program &program, std::int32_t textIndex) const
{
	const etg::TextConstant &textConstant = program.textConstants.at(static_cast<std::size_t>(textIndex));
	if (textConstant.textKind == etg::TextKind::label && TheGameText != nullptr)
	{
		Bool exists = FALSE;
		UnicodeString labelText = TheGameText->fetch(AsciiString(textConstant.utf8.c_str()), &exists);
		if (exists)
			return labelText;
	}
	// The font code takes 16 bits on every platform: a character above U+FFFF becomes U+FFFD, as the
	// map strings do (GameTextManager::initMapStrings).
	UnicodeString result;
	for (std::size_t offset = 0; offset < textConstant.utf8.size();)
	{
		const char32_t character = end_map::nextUtf8CodePoint(textConstant.utf8, offset);
		if (character <= 0xFFFF)
			result.concat(WideChar(character));
		else
			result.concat(WideChar(0xFFFD));
	}
	return result;
}
