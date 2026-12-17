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

// GeneralsX @feature fnc12 09/12/2026 Map links from the web: the main menu's download box (GameClient/MapLinkDialog.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameClient/MapLinkDialog.h"

#include "Common/EndMapSource.h"
#include "Common/NameKeyGenerator.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/MapLinkTexts.h"
#include "GameClient/MapUtil.h"
#include "GameClient/MessageBox.h"
#include "GameClient/OnlineConnectDialog.h"

#include "end_links/map_file_checker.h"
#include "end_links/map_manifest_parser.h"
#include "end_links/map_site.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <system_error>

#if END_ONLINE_RELAY
#include "end_online/http_file_download.h"
#endif

namespace {
    constexpr std::uint64_t maximumManifestSize = 64 * 1024;

    constexpr long httpOk = 200;

    constexpr long httpNotFound = 404;

    // CANCEL closes the box itself (gogoMessageBox); the dialog sees it on its next update.
    Bool cancelPressed = FALSE;

    void pressCancel() {
        cancelPressed = TRUE;
    }

    MapLinkTexts mapLinkTexts() {
        return MapLinkTexts(OnlineConnectDialog::russianTexts());
    }

#if END_ONLINE_RELAY
    end_online::HttpFileDownload manifestDownload;

    end_online::HttpFileDownload fileDownload;
#endif

    AsciiString lowercase(const std::string& text) {
        AsciiString result(text.c_str());
        result.toLower();
        return result;
    }

    // The key names <...>[/\]<install name>[/\]<install name>.endmap (MapCache keys are lowercase, either separator).
    Bool isKeyOf(const AsciiString& key, const std::string& installName) {
        const AsciiString name = lowercase(installName);
        const std::string_view keyText(key.str(), size_t(key.getLength()));
        const std::string_view nameText(name.str(), size_t(name.getLength()));
        const std::string fileName = std::string(nameText) + ".endmap";
        if (keyText.size() < fileName.size() + nameText.size() + 2 || !keyText.ends_with(fileName)) {
            return FALSE;
        }
        const std::string_view folder = keyText.substr(0, keyText.size() - fileName.size());
        if (folder.back() != '/' && folder.back() != '\\') {
            return FALSE;
        }
        const std::string_view folderName = folder.substr(0, folder.size() - 1);
        if (!folderName.ends_with(nameText)) {
            return FALSE;
        }
        const char before = folderName.at(folderName.size() - nameText.size() - 1);
        return before == '/' || before == '\\';
    }
}

void MapLinkDialog::open(const end_links::MapLink& mapLink) {
    this->close();
    this->mapLink = mapLink;
    this->mapManifest.reset();
    this->finishedKey.clear();
    this->stage = Stage::manifest;
    this->shownPercent = 101;
    this->opened = TRUE;
    cancelPressed = FALSE;
    this->showBox(mapLinkTexts().checking());
#if END_ONLINE_RELAY
    manifestDownload.start(end_links::MapSite().manifestUrl(mapLink), maximumManifestSize);
#else
    this->fail(MapLinkFailure::network);
#endif
}

Bool MapLinkDialog::isOpen() const {
    return this->opened;
}

Bool MapLinkDialog::wantsOnline() const {
    return this->mapLink.mode == end_links::MapLinkMode::online;
}

AsciiString MapLinkDialog::update() {
    if (!this->opened) {
        return AsciiString::TheEmptyString;
    }
    if (cancelPressed) {
        // The box closed itself.
        this->box = nullptr;
        this->close();
        return AsciiString::TheEmptyString;
    }
    if (this->stage == Stage::manifest) {
        this->followManifest();
    } else {
        this->followFile();
    }
    if (this->finishedKey.isEmpty()) {
        return AsciiString::TheEmptyString;
    }
    AsciiString key = this->finishedKey;
    this->close();
    return key;
}

void MapLinkDialog::followManifest() {
#if END_ONLINE_RELAY
    manifestDownload.update();
    if (!manifestDownload.done()) {
        return;
    }
    if (manifestDownload.status() == 0) {
        this->fail(MapLinkFailure::network);
        return;
    }
    if (manifestDownload.status() == httpNotFound) {
        this->fail(MapLinkFailure::notFound);
        return;
    }
    this->mapManifest = end_links::MapManifestParser().parse(manifestDownload.body(), this->mapLink);
    manifestDownload.cancel();
    if (manifestDownload.status() != httpOk || !this->mapManifest.has_value()) {
        this->fail(MapLinkFailure::notFound);
        return;
    }
    if (TheMapCache != nullptr) {
        TheMapCache->updateCache();
    }
    this->finishedKey = this->installedKey(FALSE);
    if (!this->finishedKey.isEmpty()) {
        DEBUG_LOG(("MapLinkDialog: %s is installed and current", this->finishedKey.str()));
        return;
    }
    this->stage = Stage::file;
    this->setBoxText(mapLinkTexts().downloading(
        std::wstring(this->mapManifest->installName.begin(), this->mapManifest->installName.end()),
        0,
        this->mapManifest->size));
    fileDownload.start(end_links::MapSite().fileUrl(*this->mapManifest), this->mapManifest->size);
#endif
}

void MapLinkDialog::followFile() {
#if END_ONLINE_RELAY
    const end_links::MapManifest& manifest = *this->mapManifest;
    fileDownload.update();
    const std::uint64_t received = fileDownload.body().size();
    const std::uint64_t percent = received * 100 / manifest.size;
    if (percent != this->shownPercent) {
        this->shownPercent = percent;
        this->setBoxText(
            mapLinkTexts().downloading(std::wstring(manifest.installName.begin(), manifest.installName.end()),
                                       received,
                                       manifest.size));
    }
    if (!fileDownload.done()) {
        return;
    }
    if (fileDownload.status() == 0) {
        this->fail(MapLinkFailure::network);
        return;
    }
    if (fileDownload.status() != httpOk) {
        this->fail(MapLinkFailure::notFound);
        return;
    }
    if (!end_links::MapFileChecker().matches(fileDownload.body(), manifest)) {
        this->fail(MapLinkFailure::damaged);
        return;
    }
    if (!this->writePlayerCopy(fileDownload.body())) {
        this->fail(MapLinkFailure::notSaved);
        return;
    }
    fileDownload.cancel();
    TheMapCache->updateCache();
    this->finishedKey = this->installedKey(TRUE);
    if (this->finishedKey.isEmpty()) {
        this->fail(MapLinkFailure::notListed);
    }
#endif
}

AsciiString MapLinkDialog::installedKey(Bool onlyPlayerCopy) const {
    if (TheMapCache == nullptr || !this->mapManifest.has_value()) {
        return AsciiString::TheEmptyString;
    }
    const end_links::MapManifest& manifest = *this->mapManifest;
    const end_links::MapFileChecker mapFileChecker;
    const EndMapSource endMapSource;
    // The player's copy, read by its real name (Linux is case sensitive; MapCache keys are lowercase).
    const std::optional<std::string> playerBytes = endMapSource.readFile(this->playerCopyPath());
    const Bool playerCopyCurrent = playerBytes.has_value() && mapFileChecker.matches(*playerBytes, manifest);
    for (const auto& [key, mapMetaData]: *TheMapCache) {
        if (!isKeyOf(key, manifest.installName)) {
            continue;
        }
        if (!mapMetaData.m_isOfficial) {
            if (playerCopyCurrent) {
                return key;
            }
            continue;
        }
        if (onlyPlayerCopy) {
            continue;
        }
        const std::optional<std::string> shippedBytes =
            endMapSource.readFile(std::string_view(key.str(), size_t(key.getLength())));
        if (shippedBytes.has_value() && mapFileChecker.matches(*shippedBytes, manifest)) {
            return key;
        }
    }
    return AsciiString::TheEmptyString;
}

std::string MapLinkDialog::playerCopyFolder() const {
    std::string folder(TheMapCache->getUserMapDir().str());
    folder.push_back('/');
    folder.append(this->mapManifest->installName);
    return folder;
}

std::string MapLinkDialog::playerCopyPath() const {
    return this->playerCopyFolder() + "/" + this->mapManifest->installName + ".endmap";
}

Bool MapLinkDialog::writePlayerCopy(const std::string& bytes) const {
    // UTF-8 paths: the game runs with the UTF-8 code page on Windows (GeneralsMD/Code/Main/app.manifest).
    std::error_code error;
    std::filesystem::create_directories(std::filesystem::path(this->playerCopyFolder()), error);
    const std::string path = this->playerCopyPath();
    const std::string partPath = path + ".download";
    {
        std::ofstream stream(std::filesystem::path(partPath), std::ios::binary | std::ios::trunc);
        stream.write(bytes.data(), std::streamsize(bytes.size()));
        if (!stream) {
            return FALSE;
        }
    }
    // Whole or not at all: the old copy goes only once the new one is written.
    std::filesystem::rename(std::filesystem::path(partPath), std::filesystem::path(path), error);
    if (error) {
        std::filesystem::remove(std::filesystem::path(partPath), error);
        return FALSE;
    }
    return TRUE;
}

void MapLinkDialog::showBox(const std::wstring& text) {
    const MapLinkTexts texts = mapLinkTexts();
    this->box = TheWindowManager->gogoMessageBox(-1,
                                                 -1,
                                                 -1,
                                                 -1,
                                                 MSG_BOX_CANCEL,
                                                 UnicodeString(texts.title().c_str()),
                                                 UnicodeString(text.c_str()),
                                                 nullptr,
                                                 nullptr,
                                                 nullptr,
                                                 pressCancel);
    if (this->box == nullptr) {
        return;
    }
    GameWindow* cancelButton =
        TheWindowManager->winGetWindowFromId(this->box, TheNameKeyGenerator->nameToKey("MessageBox.wnd:ButtonCancel"));
    if (cancelButton != nullptr) {
        GadgetButtonSetText(cancelButton, UnicodeString(texts.cancelButton().c_str()));
    }
}

void MapLinkDialog::setBoxText(const std::wstring& text) {
    if (this->box == nullptr) {
        return;
    }
    GameWindow* message =
        TheWindowManager->winGetWindowFromId(this->box,
                                             TheNameKeyGenerator->nameToKey("MessageBox.wnd:StaticTextMessage"));
    if (message != nullptr) {
        GadgetStaticTextSetText(message, UnicodeString(text.c_str()));
    }
}

void MapLinkDialog::fail(MapLinkFailure mapLinkFailure) {
    this->close();
    const MapLinkTexts texts = mapLinkTexts();
    MessageBoxOk(UnicodeString(texts.title().c_str()), UnicodeString(texts.failed(mapLinkFailure).c_str()), nullptr);
}

void MapLinkDialog::close() {
#if END_ONLINE_RELAY
    manifestDownload.cancel();
    fileDownload.cancel();
#endif
    if (this->box != nullptr) {
        TheWindowManager->winDestroy(this->box);
        this->box = nullptr;
    }
    this->opened = FALSE;
    cancelPressed = FALSE;
}
