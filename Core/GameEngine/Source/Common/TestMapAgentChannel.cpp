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


#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/TestMapAgentChannel.h"

#include "Common/MessageStream.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/ThingTemplate.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/ScriptEngine.h"
#include "GameLogic/TerrainLogic.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/BodyModule.h"

#include <cmath>
#include <format>
#include <istream>
#include <ostream>

namespace {
    // A person sees a hit (the flash, the bar dropping) for about a second.
    constexpr UnsignedInt hitShownFrames = LOGICFRAMES_PER_SECOND;

    Int roundedToTen(Real value) {
        return static_cast<Int>(std::lround(value / 10.0f)) * 10;
    }

    std::string_view yesNo(Bool value) {
        return value ? "true" : "false";
    }
}

TestMapAgentChannel::TestMapAgentChannel(std::istream& input,
                                         std::ostream& output,
                                         UnsignedInt intervalFrames,
                                         std::string_view counterNames) :
    input(input), output(output), intervalFrames(intervalFrames > 0 ? intervalFrames : 1) {
    while (!counterNames.empty()) {
        const std::size_t separator = counterNames.find(';');
        if (const std::string_view name = counterNames.substr(0, separator); !name.empty()) {
            this->counterNames.emplace_back(name);
        }
        counterNames.remove_prefix(separator == std::string_view::npos ? counterNames.size() : separator + 1);
    }
}

Bool TestMapAgentChannel::hasQuit() const {
    return this->quit;
}

void TestMapAgentChannel::update(UnsignedInt frame) {
    if (this->quit || frame % this->intervalFrames != 0) {
        return;
    }
    const Player* localPlayer = ThePlayerList != nullptr ? ThePlayerList->getLocalPlayer() : nullptr;
    if (localPlayer == nullptr) {
        return;
    }
    this->output << "AGENT_VIEW " << this->view(frame, *localPlayer) << std::endl;
    std::string line;
    if (!std::getline(this->input, line)) {
        this->quit = TRUE;
        return;
    }
    const TestMapAgentOrderList orderList = this->orderParser.parseLine(line);
    this->orderResults = orderList.errors;
    for (const TestMapAgentOrder& order: orderList.orders) {
        this->orderResults.push_back(this->apply(order, *localPlayer));
    }
    this->quit = orderList.quit ? TRUE : FALSE;
}

std::string TestMapAgentChannel::view(UnsignedInt frame, const Player& localPlayer) {
    std::string own;
    std::string seen;
    std::set<UnsignedInt> ownNow;
    for (Object* viewedObject = TheGameLogic->getFirstObject(); viewedObject != nullptr;
         viewedObject = viewedObject->getNextObject()) {
        if (!this->isShown(*viewedObject)) {
            continue;
        }
        const Bool isOwn = viewedObject->getControllingPlayer() == &localPlayer;
        if (!isOwn && !this->isSeenBy(*viewedObject, localPlayer)) {
            continue;
        }
        std::string& list = isOwn ? own : seen;
        if (!list.empty()) {
            list += ',';
        }
        list += this->objectView(*viewedObject, localPlayer, frame);
        if (isOwn) {
            ownNow.insert(UnsignedInt(viewedObject->getID()));
        }
    }
    std::string lost;
    for (const UnsignedInt objectId: this->ownObjectIds) {
        if (ownNow.count(objectId) == 0) {
            lost += std::format("{}{}", lost.empty() ? "" : ",", objectId);
        }
    }
    this->ownObjectIds = std::move(ownNow);
    std::string counters;
    for (const std::string& name: this->counterNames) {
        const TCounter* counter = TheScriptEngine != nullptr ? TheScriptEngine->getCounter(AsciiString(name.c_str()))
                                                             : nullptr;
        counters +=
            std::format("{}{}:{}", counters.empty() ? "" : ",", this->quoted(name), counter ? counter->value : 0);
    }
    std::string results;
    for (const std::string& result: this->orderResults) {
        results += std::format("{}{}", results.empty() ? "" : ",", this->quoted(result));
    }
    return std::format(R"({{"frame":{},"seconds":{:.1f},"own":[{}],"seen":[{}],"lost":[{}],"counters":{{{}}},)"
                       R"("orders":[{}]}})",
                       frame,
                       Real(frame) / LOGICFRAMES_PER_SECOND,
                       own,
                       seen,
                       lost,
                       counters,
                       results);
}

std::string
TestMapAgentChannel::objectView(const Object& viewedObject, const Player& localPlayer, UnsignedInt frame) const {
    std::string_view side = "own";
    if (viewedObject.getControllingPlayer() != &localPlayer) {
        switch (localPlayer.getRelationship(viewedObject.getTeam())) {
            case ENEMIES:
                side = "enemy";
                break;
            case ALLIES:
                side = "ally";
                break;
            default:
                side = "neutral";
                break;
        }
    }
    std::string_view health = "none";
    std::string_view damage = "pristine";
    Bool hit = FALSE;
    if (const BodyModuleInterface* body = viewedObject.getBodyModule(); body != nullptr && body->getMaxHealth() > 0.0f) {
        health = this->healthBarBand.nameFor(body->getHealth() / body->getMaxHealth());
        if (body->getDamageState() == BODY_DAMAGED) {
            damage = "damaged";
        } else if (body->getDamageState() >= BODY_REALLYDAMAGED) {
            damage = "badly";
        }
        if (const UnsignedInt* lastDamageFrame = body->getLastDamageTimestamp()) {
            hit = *lastDamageFrame + hitShownFrames >= frame && *lastDamageFrame <= frame;
        }
    }
    const AIUpdateInterface* ai = viewedObject.getAIUpdateInterface();
    const ObjectStatusMaskType status = viewedObject.getStatusBits();
    const Bool stealthed = status.test(OBJECT_STATUS_STEALTHED);
    const Coord3D& position = *viewedObject.getPosition();
    return std::format(R"({{"id":{},"name":{},"type":{},"side":"{}","x":{},"y":{},"health":"{}","damage":"{}",)"
                       R"("moving":{},"attacking":{},"hidden":{},"detected":{},"inside":{},"hit":{},"structure":{}}})",
                       UnsignedInt(viewedObject.getID()),
                       this->quoted(viewedObject.getName().str()),
                       this->quoted(viewedObject.getTemplate()->getName().str()),
                       side,
                       roundedToTen(position.x),
                       roundedToTen(position.y),
                       health,
                       damage,
                       yesNo(ai != nullptr && ai->isMoving()),
                       yesNo(status.test(OBJECT_STATUS_IS_ATTACKING)),
                       yesNo(stealthed && !status.test(OBJECT_STATUS_DETECTED)),
                       yesNo(stealthed && status.test(OBJECT_STATUS_DETECTED)),
                       yesNo(viewedObject.getContainedBy() != nullptr),
                       yesNo(hit),
                       yesNo(viewedObject.isKindOf(KINDOF_STRUCTURE)));
}

Bool TestMapAgentChannel::isShown(const Object& viewedObject) const {
    if (viewedObject.isEffectivelyDead() || viewedObject.isKindOf(KINDOF_PROJECTILE)) {
        return FALSE;
    }
    return viewedObject.isKindOf(KINDOF_INFANTRY) || viewedObject.isKindOf(KINDOF_VEHICLE) ||
           viewedObject.isKindOf(KINDOF_AIRCRAFT) || viewedObject.isKindOf(KINDOF_STRUCTURE);
}

Bool TestMapAgentChannel::isSeenBy(const Object& viewedObject, const Player& localPlayer) const {
    const ObjectShroudStatus shroudStatus = viewedObject.getShroudedStatus(localPlayer.getPlayerIndex());
    if (shroudStatus != OBJECTSHROUD_CLEAR && shroudStatus != OBJECTSHROUD_PARTIAL_CLEAR) {
        return FALSE;
    }
    if (viewedObject.getContainedBy() != nullptr) {
        return FALSE;
    }
    // A stealthed object of another player is seen only while a detector of the local player's side reveals it.
    const ObjectStatusMaskType status = viewedObject.getStatusBits();
    return !status.test(OBJECT_STATUS_STEALTHED) || status.test(OBJECT_STATUS_DETECTED);
}

std::string TestMapAgentChannel::apply(const TestMapAgentOrder& order, const Player& localPlayer) {
    std::string objectList;
    std::vector<ObjectID> selectedIds;
    for (const std::uint32_t objectId: order.objectIds) {
        objectList += std::format("{}{}", objectList.empty() ? "" : "+", objectId);
        const Object* orderedObject = TheGameLogic->findObjectByID(ObjectID(objectId));
        if (orderedObject == nullptr || orderedObject->isEffectivelyDead() ||
            orderedObject->getControllingPlayer() != &localPlayer) {
            return std::format("{}: not an object of yours", objectId);
        }
        selectedIds.push_back(orderedObject->getID());
    }
    GameMessage* selection = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
    selection->appendBooleanArgument(TRUE);
    for (const ObjectID selectedId: selectedIds) {
        selection->appendObjectIDArgument(selectedId);
    }
    switch (order.kind) {
        case TestMapAgentOrder::Kind::move:
        case TestMapAgentOrder::Kind::attackMove: {
            Coord3D position;
            position.x = order.x;
            position.y = order.y;
            position.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight(position.x, position.y) : 0.0f;
            const Bool isMove = order.kind == TestMapAgentOrder::Kind::move;
            GameMessage* message =
                TheMessageStream->appendMessage(isMove ? GameMessage::MSG_DO_MOVETO : GameMessage::MSG_DO_ATTACKMOVETO);
            message->appendLocationArgument(position);
            return std::format("{} {} {:.0f} {:.0f}: ok", isMove ? "move" : "attackmove", objectList, order.x, order.y);
        }
        case TestMapAgentOrder::Kind::attack: {
            const Object* target = TheGameLogic->findObjectByID(ObjectID(order.targetId));
            if (target == nullptr || !this->isSeenBy(*target, localPlayer)) {
                return std::format("attack {} {}: no such target in sight", objectList, order.targetId);
            }
            GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_DO_ATTACK_OBJECT);
            message->appendObjectIDArgument(target->getID());
            return std::format("attack {} {}: ok", objectList, order.targetId);
        }
        case TestMapAgentOrder::Kind::stop:
            TheMessageStream->appendMessage(GameMessage::MSG_DO_STOP);
            return std::format("stop {}: ok", objectList);
    }
    return "unknown order";
}

std::string TestMapAgentChannel::quoted(std::string_view text) const {
    std::string result = "\"";
    for (const char character: text) {
        if (character == '"' || character == '\\') {
            result += '\\';
            result += character;
        } else if (static_cast<unsigned char>(character) < 0x20) {
            result += ' ';
        } else {
            result += character;
        }
    }
    result += '"';
    return result;
}
