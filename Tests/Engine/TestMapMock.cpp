#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "TestMapMock.h"

Bool TestMapMock::isRequested() const {
    this->calls.push_back(IsRequestedCall{});
    return this->isRequestedResult;
}

Bool TestMapMock::isTestPlay() const {
    this->calls.push_back(IsTestPlayCall{});
    return this->isTestPlayResult;
}

Int TestMapMock::runHeadless() {
    this->calls.push_back(RunHeadlessCall{});
    return this->runHeadlessResult;
}

void TestMapMock::startQueued() {
    this->calls.push_back(StartQueuedCall{});
}

void TestMapMock::updateOrders() {
    this->calls.push_back(UpdateOrdersCall{});
}

void TestMapMock::noteStartPositionObject(const Team* team) {
    this->calls.push_back(NoteStartPositionObjectCall{team});
}

void TestMapMock::noteStartingCamera(std::string_view waypointName) {
    this->calls.push_back(NoteStartingCameraCall{std::string(waypointName)});
}

void TestMapMock::noteObjectDied(const Object& object, const DamageInfo& damageInfo) {
    this->calls.push_back(NoteObjectDiedCall{&object, &damageInfo});
}

void TestMapMock::noteObjectContents(UnsignedInt count) {
    this->calls.push_back(NoteObjectContentsCall{count});
}

void TestMapMock::noteObjectContentsRefused(const Object& containerObject, std::string_view reason) {
    this->calls.push_back(NoteObjectContentsRefusedCall{&containerObject, std::string(reason)});
}
