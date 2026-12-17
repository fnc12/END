/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------
//
//                       Westwood Studios Pacific.
//
//                       Confidential Information
//                Copyright(C) 2001 - All Rights Reserved
//
//----------------------------------------------------------------------------
//
// Project:   RTS3
//
// File name: GameText.cpp
//
// Created:   11/07/01
//
//----------------------------------------------------------------------------

//----------------------------------------------------------------------------
//         Includes
//----------------------------------------------------------------------------

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include <array>

#include "GameClient/GameText.h"
#include "GameClient/EndMenuText.h"
#include "Common/Language.h"
#include "Common/Registry.h"
#include "GameClient/LanguageFilter.h"
#include "Common/Debug.h"
#include "Common/UnicodeString.h"
#include "Common/AsciiString.h"
#include "Common/GlobalData.h"
#include "Common/file.h"
#include "Common/FileSystem.h"
#include "Common/version.h"

#include "Common/EndMapSource.h"
#include "end_map/map_string_file.h"
#include "end_map/map_string_row.h"
#include "end_map/utf8_text.h"

//----------------------------------------------------------------------------
//         Externals
//----------------------------------------------------------------------------

#if defined(RTS_DEBUG)
Bool g_useStringFile = TRUE;
#endif

//----------------------------------------------------------------------------
//         Defines
//----------------------------------------------------------------------------

#define CSF_ID (('C' << 24) | ('S' << 16) | ('F' << 8) | (' '))
#define CSF_LABEL (('L' << 24) | ('B' << 16) | ('L' << 8) | (' '))
#define CSF_STRING (('S' << 24) | ('T' << 16) | ('R' << 8) | (' '))
#define CSF_STRINGWITHWAVE (('S' << 24) | ('T' << 16) | ('R' << 8) | ('W'))
#define CSF_VERSION 3

#define STRING_FILE 0
#define CSF_FILE 1
#define MAX_UITEXT_LENGTH (10 * 1024)
//----------------------------------------------------------------------------
//         Private Types
//----------------------------------------------------------------------------

//===============================
// StringInfo
//===============================

struct StringInfo {
    AsciiString label;
    UnicodeString text;
    AsciiString speech;
};

struct StringLookUp {
    AsciiString* label;
    StringInfo* info;
};

//===============================
// CSFHeader
//===============================

struct CSFHeader {
    Int id;
    Int version;
    Int num_labels;
    Int num_strings;
    Int skip;
    Int langid;
};

//===============================
// struct NoString
//===============================

struct NoString {
    struct NoString* next;
    UnicodeString text;
};

//===============================
// GameTextManager
//===============================

class GameTextManager : public GameTextInterface {
  public:
    GameTextManager();
    ~GameTextManager() override;

    void init() override;  ///< Initializes the text system
    virtual void deinit();  ///< Shuts down the text system
    void update() override {};  ///< update text manager
    void reset() override;  ///< Resets the text system

    UnicodeString fetch(const Char* label,
                        Bool* exists = nullptr) override;  ///< Returns the associated labeled unicode text
    UnicodeString fetch(AsciiString label,
                        Bool* exists = nullptr) override;  ///< Returns the associated labeled unicode text
    UnicodeString fetchFormat(const Char* label, ...) override;
    UnicodeString fetchOrSubstitute(const Char* label, const WideChar* substituteText) override;
    UnicodeString fetchOrSubstituteFormat(const Char* label, const WideChar* substituteFormat, ...) override;
    UnicodeString fetchOrSubstituteFormatVA(const Char* label, const WideChar* substituteFormat, va_list args) override;

    AsciiStringVec& getStringsWithLabelPrefix(AsciiString label) override;

    void initMapStringFile(std::string_view filename) override;
    void initMapStrings(const std::vector<end_map::MapStringRow>& mapStringRows) override;

  protected:
    Int m_textCount;
    Int m_maxLabelLen;
    Char m_buffer[MAX_UITEXT_LENGTH];
    // GeneralsX @refactor fnc12 16/12/2026 std::array, not C arrays (AGENTS.md).
    std::array<Char, MAX_UITEXT_LENGTH> m_buffer2;
    std::array<Char, MAX_UITEXT_LENGTH> m_buffer3;
    WideChar m_tbuffer[MAX_UITEXT_LENGTH * 2];

    StringInfo* m_stringInfo;
    StringLookUp* m_stringLUT;
    StringInfo* m_fallbackStringInfo;
    StringLookUp* m_fallbackStringLUT;
    Int m_fallbackTextCount;
    // GeneralsX @bugfix UnicodeApocalypse 10/09/2026 Overlay strings shipped by the official retail patch (Data\Patch.str) that the base CSF never got updated with.
    StringInfo* m_patchStringInfo;
    StringLookUp* m_patchStringLUT;
    Int m_patchTextCount;
    Bool m_initialized;
#if defined(RTS_DEBUG)
    Bool m_jabberWockie;
    Bool m_munkee;
#endif
    NoString* m_noStringList;
    Int m_useStringFile;
    LanguageID m_language;
    UnicodeString m_failed;

    // GeneralsX @refactor fnc12 01/12/2026 The map's string table owns itself (no new/delete).
    std::vector<StringInfo> m_mapStringInfo;
    std::vector<StringLookUp> m_mapStringLUT;
    Int m_mapTextCount;

    /// m_asciiStringVec will be altered every time that getStringsWithLabelPrefix is called,
    /// so don't simply store a pointer to it.
    AsciiStringVec m_asciiStringVec;

    void stripSpaces(WideChar* string);
    void removeLeadingAndTrailing(Char* m_buffer);
    void readToEndOfQuote(File* file, Char* in, Char* out, Char* wavefile, Int maxBufLen);
    void reverseWord(Char* file, Char* lp);
    void translateCopy(WideChar* outbuf, Char* inbuf);
    Bool getStringCount(const Char* filename, Int& textCount);
    Bool getCSFInfo(const Char* filename, Int& textCount, LanguageID& language, FileInstance instance = 0);
    Bool
    parseCSF(const Char* filename, StringInfo* stringInfo, Int textCount, Int& maxLabelLen, FileInstance instance = 0);
    Bool parseStringFile(const char* filename, StringInfo* outStringInfo = nullptr, Int* outTextCount = nullptr);
    void buildMapStringLookUp();
    // GeneralsX @feature fnc12 10/12/2026 END's own menu texts are Russian (GameClient/EndMenuText.h): the registry
    // language is, or EA's own menu text is (a Russian CSF over an English install: NETWORK in the main menu).
    Bool isEndMenuTextRussian();
    Bool readLine(char* buffer, Int max, File* file);
    Char readChar(File* file);
};

static int __cdecl compareLUT(const void*, const void*);

// GeneralsX @bugfix UnicodeApocalypse 10/09/2026 Builds a sorted StringLookUp[] over a StringInfo[].
static StringLookUp* buildSortedLUT(StringInfo* info, Int count);

// GeneralsX @bugfix UnicodeApocalypse 10/09/2026 True if a sorted StringLookUp[] has an exact-match label.
// GeneralsX @refactor fnc12 01/12/2026 Named without the abbreviation (was lutContainsLabel).
static Bool lookUpTableContainsLabel(StringLookUp* lut, Int count, const AsciiString& label);
//----------------------------------------------------------------------------
//         Private Data
//----------------------------------------------------------------------------

//----------------------------------------------------------------------------
//         Public Data
//----------------------------------------------------------------------------

GameTextInterface* TheGameText = nullptr;

//----------------------------------------------------------------------------
//         Private Prototypes
//----------------------------------------------------------------------------

//----------------------------------------------------------------------------
//         Private Functions
//----------------------------------------------------------------------------

//----------------------------------------------------------------------------
//         Public Functions
//----------------------------------------------------------------------------

//============================================================================
// CreateGameTextInterface
//============================================================================

GameTextInterface* CreateGameTextInterface() {
    return NEW GameTextManager;
}

//============================================================================
// GameTextManager::GameTextManager
//============================================================================

GameTextManager::GameTextManager() :
    m_textCount(0), m_maxLabelLen(0), m_stringInfo(nullptr), m_stringLUT(nullptr), m_fallbackStringInfo(nullptr),
    m_fallbackStringLUT(nullptr), m_fallbackTextCount(0), m_patchStringInfo(nullptr), m_patchStringLUT(nullptr),
    m_patchTextCount(0), m_initialized(FALSE), m_noStringList(nullptr),
#if defined(RTS_DEBUG)
    m_jabberWockie(FALSE), m_munkee(FALSE), m_useStringFile(g_useStringFile),
#else
    m_useStringFile(TRUE),
#endif
    m_failed(L"***FATAL*** String Manager failed to initialize properly") {
    for (Int i = 0; i < MAX_UITEXT_LENGTH; i++) {
        m_buffer[i] = 0;
    }
    m_buffer2.fill(0);
    m_buffer3.fill(0);
}

//============================================================================
// GameTextManager::~GameTextManager
//============================================================================

GameTextManager::~GameTextManager() {
    deinit();
}

//============================================================================
// GameTextManager::init
//============================================================================

extern const Char* g_strFile;
extern const Char* g_csfFile;

void GameTextManager::init() {
    AsciiString csfFile;
    csfFile.format(g_csfFile, GetRegistryLanguage().str());
    Int format;

    // GeneralsX @bugfix BenderAI 16/02/2026 - Debug CSF init
    fprintf(stderr, "[CSF] init() - START\n");

    if (m_initialized) {
        return;
    }

    m_initialized = TRUE;

    m_maxLabelLen = 0;
#if defined(RTS_DEBUG)
    if (TheGlobalData) {
        m_jabberWockie = TheGlobalData->m_jabberOn;
        m_munkee = TheGlobalData->m_munkeeOn;
    }
#endif

    if (m_useStringFile && getStringCount(g_strFile, m_textCount)) {
        format = STRING_FILE;
    } else if (getCSFInfo(csfFile.str(), m_textCount, m_language)) {
        fprintf(stderr, "[CSF] init() - getCSFInfo OK, textCount=%d\n", m_textCount);
        format = CSF_FILE;
    } else {
        fprintf(stderr, "[CSF] init() - getCSFInfo FAILED\n");
        return;
    }

    if (m_textCount == 0) {
        return;
    }

    //Allocate StringInfo Array

    m_stringInfo = NEW StringInfo[m_textCount];

    if (m_stringInfo == nullptr) {
        deinit();
        return;
    }

    if (format == STRING_FILE) {
        if (parseStringFile(g_strFile) == FALSE) {
            deinit();
            return;
        }
    } else {
        fprintf(stderr, "[CSF] init() - Calling parseCSF()...\n");
        if (!parseCSF(csfFile.str(), m_stringInfo, m_textCount, m_maxLabelLen)) {
            fprintf(stderr, "[CSF] init() - parseCSF FAILED\n");
            deinit();
            return;
        }
        fprintf(stderr, "[CSF] init() - parseCSF SUCCESS\n");
    }

    m_stringLUT = NEW StringLookUp[m_textCount];

    StringLookUp* lut = m_stringLUT;
    StringInfo* info = m_stringInfo;

    for (Int i = 0; i < m_textCount; i++) {
        lut->info = info;
        lut->label = &info->label;
        lut++;
        info++;
    }

    qsort(m_stringLUT, m_textCount, sizeof(StringLookUp), compareLUT);

    // GeneralsX @bugfix BenderAI 22/05/2026 Load fallback CSF instance when a mod provides an incomplete table.
    if (format == CSF_FILE) {
        Int fallbackCount = 0;
        LanguageID originalLanguage = m_language;

        if (getCSFInfo(csfFile.str(), fallbackCount, m_language, 1) && fallbackCount > 0) {
            m_fallbackStringInfo = NEW StringInfo[fallbackCount];

            if (m_fallbackStringInfo != nullptr) {
                Int fallbackMaxLabelLen = m_maxLabelLen;
                if (parseCSF(csfFile.str(), m_fallbackStringInfo, fallbackCount, fallbackMaxLabelLen, 1)) {
                    m_fallbackTextCount = fallbackCount;
                    m_maxLabelLen = max(m_maxLabelLen, fallbackMaxLabelLen);

                    m_fallbackStringLUT = NEW StringLookUp[m_fallbackTextCount];

                    if (m_fallbackStringLUT != nullptr) {
                        StringLookUp* fallbackLut = m_fallbackStringLUT;
                        StringInfo* fallbackInfo = m_fallbackStringInfo;

                        for (Int i = 0; i < m_fallbackTextCount; i++) {
                            fallbackLut->info = fallbackInfo;
                            fallbackLut->label = &fallbackInfo->label;
                            fallbackLut++;
                            fallbackInfo++;
                        }

                        qsort(m_fallbackStringLUT, m_fallbackTextCount, sizeof(StringLookUp), compareLUT);
                    } else {
                        delete[] m_fallbackStringInfo;
                        m_fallbackStringInfo = nullptr;
                        m_fallbackTextCount = 0;
                    }
                } else {
                    delete[] m_fallbackStringInfo;
                    m_fallbackStringInfo = nullptr;
                }
            }
        }

        m_language = originalLanguage;
    }

    // GeneralsX @bugfix UnicodeApocalypse 10/09/2026 Merge data/patch.str, the retail patch's plain-text
    // string overlay (e.g. Custom Missions, v1.05) that never got folded into generals.csf. Missing on
    // unpatched installs, and expected to be absent then.
    {
        const Char* PATCH_STR_FILE = "data/patch.str";

        // GeneralsX @bugfix UnicodeApocalypse 10/09/2026 getStringCount() pads by 500; actualPatchCount below is the real check.
        Int patchCount = 0;
        if (getStringCount(PATCH_STR_FILE, patchCount)) {
            m_patchStringInfo = NEW StringInfo[patchCount];

            if (m_patchStringInfo != nullptr) {
                Int actualPatchCount = 0;
                if (parseStringFile(PATCH_STR_FILE, m_patchStringInfo, &actualPatchCount) && actualPatchCount > 0) {
                    m_patchTextCount = actualPatchCount;
                    m_patchStringLUT = buildSortedLUT(m_patchStringInfo, m_patchTextCount);

                    if (m_patchStringLUT == nullptr) {
                        delete[] m_patchStringInfo;
                        m_patchStringInfo = nullptr;
                        m_patchTextCount = 0;
                    }
                } else {
                    delete[] m_patchStringInfo;
                    m_patchStringInfo = nullptr;
                }
            }
        }
    }
}

//============================================================================
// GameTextManager::deinit
//============================================================================

void GameTextManager::deinit() {

    delete[] m_stringInfo;
    m_stringInfo = nullptr;

    delete[] m_stringLUT;
    m_stringLUT = nullptr;

    delete[] m_fallbackStringInfo;
    m_fallbackStringInfo = nullptr;

    delete[] m_fallbackStringLUT;
    m_fallbackStringLUT = nullptr;

    delete[] m_patchStringInfo;
    m_patchStringInfo = nullptr;

    delete[] m_patchStringLUT;
    m_patchStringLUT = nullptr;

    m_textCount = 0;
    m_fallbackTextCount = 0;
    m_patchTextCount = 0;

    NoString* noString = m_noStringList;

    DEBUG_LOG_RAW(("\n"));
    DEBUG_LOG(("*** Missing strings ***"));
    while (noString) {
        DEBUG_LOG(("*** %ls ***", noString->text.str()));
        NoString* next = noString->next;
        delete noString;
        noString = next;
    }
    DEBUG_LOG(("*** End missing strings ***"));
    DEBUG_LOG_RAW(("\n"));

    m_noStringList = nullptr;

    m_initialized = FALSE;
}

//============================================================================
// GameTextManager::reset
//============================================================================

void GameTextManager::reset() {
    m_mapStringInfo.clear();
    m_mapStringLUT.clear();
}

//============================================================================
// GameTextManager::stripSpaces
//============================================================================

void GameTextManager::stripSpaces(WideChar* string) {
    WideChar *str, *ptr;
    WideChar ch, last = 0;
    Int skipall = TRUE;

    str = ptr = string;

    while ((ch = *ptr++) != 0) {
        if (ch == ' ') {
            if (last == ' ' || skipall) {
                continue;
            }
        }

        if (ch == '\n' || ch == '\t') {
            // remove last space
            if (last == ' ') {
                str--;
            }

            skipall = TRUE;  // skip all spaces
            last = *str++ = ch;
            continue;
        }

        last = *str++ = ch;
        skipall = FALSE;
    }

    if (last == ' ') {
        str--;
    }

    *str = 0;
}

//============================================================================
// GameTextManager::removeLeadingAndTrailing
//============================================================================

void GameTextManager::removeLeadingAndTrailing(Char* buffer) {
    // GeneralsX @refactor fnc12 01/12/2026 One declaration per statement.
    Char* first = buffer;
    Char* ptr = buffer;
    Char ch;

    while ((ch = *first) != 0 && iswspace(ch)) {
        first++;
    }

    while ((*ptr++ = *first++) != 0)
        ;

    ptr -= 2;

    while ((ptr > buffer) && (ch = *ptr) != 0 && iswspace(ch)) {
        ptr--;
    }

    ptr++;
    *ptr = 0;
}

//============================================================================
// GameTextManager::readToEndOfQuote
//============================================================================

void GameTextManager::readToEndOfQuote(File* file, Char* in, Char* out, Char* wavefile, Int maxBufLen) {
    Int slash = FALSE;
    Int state = 0;
    Int line_start = FALSE;
    Char ch;
    Int ccount = 0;
    Int len = 0;
    Int done = FALSE;

    while (maxBufLen) {
        // get next Char

        if (in) {
            if ((ch = *in++) == 0) {
                in = nullptr;  // have exhausted the input m_buffer
                ch = readChar(file);
            }
        } else {
            ch = readChar(file);
        }

        if (ch == EOF) {
            return;
        }

        if (ch == '\n') {
            line_start = TRUE;
            slash = FALSE;
            ccount = 0;
            ch = ' ';
        } else if (ch == '\\' && !slash) {
            slash = TRUE;
        } else if (ch == '\\' && slash) {
            slash = FALSE;
        } else if (ch == '"' && !slash) {
            break;  // done
        } else {
            slash = FALSE;
        }

        if (iswspace(ch)) {
            ch = ' ';
        }

        *out++ = ch;
        maxBufLen--;
    }

    *out = 0;

    while (!done) {
        // get next Char

        if (in) {
            if ((ch = *in++) == 0) {
                in = nullptr;  // have exhausted the input m_buffer
                ch = readChar(file);
            }
        } else {
            ch = readChar(file);
        }

        if (ch == '\n' || ch == EOF) {
            break;
        }

        switch (state) {

            case 0:
                if (iswspace(ch) || ch == '=') {
                    break;
                }

                state = 1;
                FALLTHROUGH;
            case 1:
                if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_') {
                    *wavefile++ = ch;
                    len++;
                    break;
                }
                state = 2;
                FALLTHROUGH;
            case 2:
                break;
        }
    }

    *wavefile = 0;

    if (len) {
        if ((ch = *(wavefile - 1)) >= '0' && ch <= '9') {
            *wavefile++ = 'e';
            *wavefile = 0;
        }
    }
}

//============================================================================
// GameTextManager::reverseWord
//============================================================================

void GameTextManager::reverseWord(Char* file, Char* lp) {
    Int first = TRUE;
    Char f, l;
    Bool ok = TRUE;

    while (ok) {
        if (file >= lp) {
            return;
        }

        f = *file;
        l = *lp;

        if (first) {
            if (f >= 'A' && f <= 'Z') {
                if (l >= 'a' && l <= 'z') {
                    f = (f - 'A') + 'a';
                    l = (l - 'a') + 'A';
                }
            }

            first = FALSE;
        }

        *lp-- = f;
        *file++ = l;
    }
}

//============================================================================
// GameTextManager::translateCopy
//============================================================================

void GameTextManager::translateCopy(WideChar* outbuf, Char* inbuf) {
    Int slash = FALSE;

#if defined(RTS_DEBUG)
    if (m_jabberWockie) {
        static Char buffer[MAX_UITEXT_LENGTH * 2];
        Char *firstLetter = nullptr, *lastLetter;
        Char* b = buffer;
        Int formatWord = FALSE;
        Char ch;

        while ((ch = *inbuf++) != 0) {
            if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'))) {
                if (firstLetter) {
                    if (!formatWord) {
                        lastLetter = b - 1;
                        reverseWord(firstLetter, lastLetter);
                    }
                    firstLetter = nullptr;
                    formatWord = FALSE;
                }
                *b++ = ch;
                if (ch == '\\') {
                    *b++ = *inbuf++;
                }
                if (ch == '%') {
                    while ((ch = *inbuf++) != 0 && !((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'))) {
                        *b++ = ch;
                    }
                    *b++ = ch;
                }
            } else {
                if (!firstLetter) {
                    firstLetter = b;
                }

                *b++ = ch;
            }
        }

        if (firstLetter) {
            lastLetter = b - 1;
            reverseWord(firstLetter, lastLetter);
        }

        *b++ = 0;
        inbuf = buffer;
    } else if (m_munkee) {
        wcscpy(outbuf, L"Munkee");
        return;
    }
#endif

    while (*inbuf != '\0') {
        if (slash == TRUE) {
            slash = FALSE;

            switch (*inbuf) {
                // in case end of string is reached
                // should never happen!!!
                case '\0':
                    return;

                case '\\':
                    *outbuf++ = '\\';
                    break;

                case '\'':
                    *outbuf++ = '\'';
                    break;

                case '\"':
                    *outbuf++ = '\"';
                    break;

                case '\?':
                    *outbuf++ = '\?';
                    break;

                case 't':
                    *outbuf++ = '\t';
                    break;

                case 'n':
                    *outbuf++ = '\n';
                    break;

                default:
                    *outbuf++ = *inbuf & 0x00FF;
                    break;
            }
        } else if (*inbuf != '\\') {
            *outbuf++ = *inbuf & 0x00FF;
        } else {
            slash = TRUE;
        }

        inbuf++;
    }
    *outbuf = 0;
}

//============================================================================
// GameTextManager::getStringCount
//============================================================================

Bool GameTextManager::getStringCount(const char* filename, Int& textCount) {
    Bool ok = TRUE;

    textCount = 0;

    File* file;
    file = TheFileSystem->openFile(filename, File::READ | File::TEXT);
    DEBUG_LOG(("Looking in %s for string file", filename));

    if (file == nullptr) {
        return FALSE;
    }

    while (ok) {
        if (!readLine(m_buffer, sizeof(m_buffer) - 1, file)) {
            break;
        }
        removeLeadingAndTrailing(m_buffer);

        if (m_buffer[0] == '"') {
            Int len = strlen(m_buffer);
            m_buffer[len] = '\n';
            m_buffer[len + 1] = 0;
            readToEndOfQuote(file, &m_buffer[1], m_buffer2.data(), m_buffer3.data(), MAX_UITEXT_LENGTH);
        } else if (stricmp(m_buffer, "END") == 0) {
            textCount++;
        }
    }

    textCount += 500;
    file->close();
    file = nullptr;
    return TRUE;
}

//============================================================================
// GameTextManager::getCSFInfo
//============================================================================

Bool GameTextManager::getCSFInfo(const Char* filename, Int& textCount, LanguageID& language, FileInstance instance) {
    CSFHeader header;
    Bool ok = FALSE;
    File* file = TheFileSystem->openFile(filename, File::READ | File::BINARY, File::BUFFERSIZE, instance);
    DEBUG_LOG(("Looking in %s for compiled string file", filename));

    if (file != nullptr) {
        if (file->read(&header, sizeof(header)) == sizeof(header)) {
            if (header.id == CSF_ID) {
                textCount = header.num_labels;

                if (header.version >= 2) {
                    language = (LanguageID)header.langid;
                } else {
                    language = LANGUAGE_ID_US;
                }

                ok = TRUE;
            }
        }

        file->close();
        file = nullptr;
    }

    return ok;
}

//============================================================================
// GameTextManager::parseCSF
//============================================================================

Bool GameTextManager::parseCSF(const Char* filename,
                               StringInfo* stringInfo,
                               Int textCount,
                               Int& maxLabelLen,
                               FileInstance instance) {
    File* file;
    Int id;
    Int len;
    Int listCount = 0;
    Bool ok = FALSE;
    CSFHeader header;

    // GeneralsX @bugfix BenderAI 16/02/2026 - Debug parseCSF
    fprintf(stderr, "[CSF] parseCSF() - START filename='%s'\n", filename);

    file = TheFileSystem->openFile(filename, File::READ | File::BINARY, File::BUFFERSIZE, instance);

    if (file == nullptr) {
        fprintf(stderr, "[CSF] parseCSF() - openFile FAILED\n");
        return FALSE;
    }

    fprintf(stderr, "[CSF] parseCSF() - File opened\n");

    if (file->read(&header, sizeof(CSFHeader)) != sizeof(CSFHeader)) {
        fprintf(stderr, "[CSF] parseCSF() - read header FAILED\n");
        return FALSE;
    }

    // GeneralsX @bugfix BenderAI 17/02/2026 - Log header for debugging
    fprintf(stderr,
            "[CSF] parseCSF() - Header: id=%#x version=%d num_labels=%d num_strings=%d skip=%d langid=%d\n",
            header.id,
            header.version,
            header.num_labels,
            header.num_strings,
            header.skip,
            header.langid);

    // GeneralsX @bugfix BenderAI 17/02/2026 - Skip extra bytes after header
    // The 'skip' field indicates how many bytes to advance before reading first label
    if (header.skip > 0) {
        fprintf(stderr, "[CSF] parseCSF() - Skipping %d bytes as indicated by header.skip\n", header.skip);
        file->seek(header.skip, File::CURRENT);
    }

    fprintf(stderr, "[CSF] parseCSF() - Starting main loop (textCount=%d)...\n", textCount);

    while (file->read(&id, sizeof(id)) == sizeof(id)) {
        Int num;
        Int num_strings;

        if (id != CSF_LABEL) {
            fprintf(stderr,
                    "[CSF] parseCSF() - ERROR: Expected CSF_LABEL (%#x), got %#x at label %d\n",
                    CSF_LABEL,
                    id,
                    listCount);
            goto quit;
        }

        file->read(&num_strings, sizeof(Int));

        file->read(&len, sizeof(Int));

        if (len) {
            file->read(m_buffer, len);
        }

        m_buffer[len] = 0;

        stringInfo[listCount].label = m_buffer;

        if (len > maxLabelLen) {
            maxLabelLen = len;
        }

        num = 0;

        while (num < num_strings) {
            file->read(&id, sizeof(Int));

            if (id != CSF_STRING && id != CSF_STRINGWITHWAVE) {
                fprintf(stderr,
                        "[CSF] parseCSF() - ERROR: Expected CSF_STRING (%#x) or CSF_STRINGWITHWAVE (%#x), got %#x at "
                        "label %d, string %d\n",
                        CSF_STRING,
                        CSF_STRINGWITHWAVE,
                        id,
                        listCount,
                        num);
                goto quit;
            }

            file->read(&len, sizeof(Int));

            if (len) {
                // GeneralsX @bugfix BenderAI 17/02/2026 Linux wchar_t compatibility
                // CSF files store 16-bit wide chars (UCS-2), but Linux wchar_t is 32-bit (UCS-4)
#ifdef _WIN32
                file->read(m_tbuffer, len * sizeof(WideChar));
#else
                uint16_t convert_buffer[MAX_UITEXT_LENGTH * 2];
                file->read(convert_buffer, len * sizeof(uint16_t));
                for (int i = 0; i < len; i++) {
                    m_tbuffer[i] = convert_buffer[i];
                }
#endif
            }

            if (num == 0) {
                // only use the first string found
                m_tbuffer[len] = 0;

                {
                    WideChar* ptr;

                    ptr = m_tbuffer;

                    while (*ptr) {
                        // GeneralsX @bugfix BenderAI 17/02/2026 Bitwise NOT for 16-bit values only
#ifdef _WIN32
                        *ptr = ~*ptr;
#else
                        // only negate the lower 16 bits (32-bit widechar on Linux)
                        *ptr = ~*ptr & 0x0000FFFF;
#endif
                        ptr++;
                    }
                }

                stripSpaces(m_tbuffer);
                stringInfo[listCount].text = m_tbuffer;
            }

            if (id == CSF_STRINGWITHWAVE) {
                file->read(&len, sizeof(Int));
                if (len) {
                    file->read(m_buffer, len);
                }
                m_buffer[len] = 0;

                if (num == 0 && len) {
                    // only use the first string found
                    stringInfo[listCount].speech = m_buffer;
                }
            }

            num++;
        }

        listCount++;

        // GeneralsX @bugfix BenderAI 17/02/2026 Progress logging every 500 labels
        if (listCount % 500 == 0) {
            fprintf(stderr, "[CSF] parseCSF() - Progress: %d/%d labels processed\n", listCount, textCount);
        }
    }

    fprintf(stderr, "[CSF] parseCSF() - Main loop complete! Processed %d/%d labels\n", listCount, textCount);
    ok = TRUE;

quit:

    fprintf(stderr,
            "[CSF] parseCSF() - Reached quit label: ok=%s, listCount=%d/%d\n",
            ok ? "TRUE" : "FALSE",
            listCount,
            textCount);

    file->close();
    file = nullptr;

    return ok;
}

//============================================================================
// GameTextManager::parseStringFile
//============================================================================

Bool GameTextManager::parseStringFile(const char* filename, StringInfo* outStringInfo, Int* outTextCount) {
    // GeneralsX @bugfix UnicodeApocalypse 10/09/2026 Allow parsing into a caller-supplied array (e.g. the Data\Patch.str overlay) instead of always writing to m_stringInfo.
    StringInfo* dest = outStringInfo ? outStringInfo : m_stringInfo;

    Int listCount = 0;
    Bool ok = TRUE;

    File* file = TheFileSystem->openFile(filename, File::READ | File::TEXT);

    if (file == nullptr) {
        return FALSE;
    }

    while (ok) {
        Int len;
        if (!readLine(m_buffer, MAX_UITEXT_LENGTH, file)) {
            break;
        }

        removeLeadingAndTrailing(m_buffer);

        if ((*(unsigned short*)m_buffer == 0x2F2F) || !m_buffer[0]) {  //	0x2F2F is Hex for //
            continue;
        }

        // make sure label is unique

        for (Int i = 0; i < listCount; i++) {
            if (stricmp(dest[i].label.str(), m_buffer) == 0) {
                DEBUG_CRASH(("String label '%s' multiply defined!", m_buffer));
            }
        }

        dest[listCount].label = m_buffer;
        len = strlen(m_buffer);

        if (len > m_maxLabelLen) {
            m_maxLabelLen = len;
        }

        Bool readString = FALSE;
        while (ok) {
            if (!readLine(m_buffer, sizeof(m_buffer) - 1, file)) {
                DEBUG_CRASH(("Unexpected end of string file"));
                ok = FALSE;
                goto quit;
            }

            removeLeadingAndTrailing(m_buffer);

            if (m_buffer[0] == '"') {
                len = strlen(m_buffer);
                m_buffer[len] = '\n';
                m_buffer[len + 1] = 0;
                readToEndOfQuote(file, &m_buffer[1], m_buffer2.data(), m_buffer3.data(), MAX_UITEXT_LENGTH);

                if (readString) {
                    // only one string per label allows
                    DEBUG_CRASH(("String label '%s' has more than one string defined!", dest[listCount].label.str()));
                } else {
                    // Copy string into new home
                    translateCopy(m_tbuffer, m_buffer2.data());
                    stripSpaces(m_tbuffer);

                    dest[listCount].text = m_tbuffer;
                    dest[listCount].speech = m_buffer3.data();
                    readString = TRUE;
                }
            } else if (stricmp(m_buffer, "END") == 0) {
                break;
            }
        }

        listCount++;
    }

quit:

    if (outTextCount) {
        *outTextCount = listCount;
    }

    file->close();
    file = nullptr;

    return ok;
}

//============================================================================
// GameTextManager::initMapStringFile
//============================================================================

// GeneralsX @bugfix fnc12 01/12/2026 Read by end_map::MapStringFile, the parser the EA map converter
// uses (END-TRIGGERS-DESIGN.md 7.13), so the map list (MapCache) and WorldBuilder read a map.str the
// way the game shows it: a file with the UTF-8 byte order mark is UTF-8, any other one is read as
// before, one byte per character. The engine's own map.str parser (parseMapStringFile) found no label
// in a file with the mark: the mark stayed at the start of the first label.
void GameTextManager::initMapStringFile(std::string_view filename) {
    const EndMapSource endMapSource;
    const std::optional<std::string> bytes = endMapSource.readFile(filename);
    if (!bytes) {
        m_mapTextCount = 0;
        m_mapStringInfo.clear();
        m_mapStringLUT.clear();
        return;
    }
    const end_map::MapStringFile mapStringFile;
    initMapStrings(mapStringFile.parse(*bytes));
}

//============================================================================
// GameTextManager::buildMapStringLookUp
//============================================================================

void GameTextManager::buildMapStringLookUp() {
    m_mapStringLUT.assign(m_mapStringInfo.size(), StringLookUp());
    for (std::size_t i = 0; i < m_mapStringInfo.size(); i++) {
        m_mapStringLUT.at(i).info = &m_mapStringInfo.at(i);
        m_mapStringLUT.at(i).label = &m_mapStringInfo.at(i).label;
    }

    qsort(m_mapStringLUT.data(), m_mapStringLUT.size(), sizeof(StringLookUp), compareLUT);
}

//============================================================================
// GameTextManager::initMapStrings
// GeneralsX @feature fnc12 01/12/2026 The rows are what parseMapStringFile made of each entry, as
// UTF-8 text (end_map::MapStringFile; a legacy map.str gives characters U+0000..U+00FF, one per
// byte): the language filter applied as parseMapStringFile does. The table has 500 empty entries
// more than strings, as initMapStringFile makes it (getStringCount).
// GeneralsX @feature fnc12 01/12/2026 Real UTF-8 (END-TRIGGERS-DESIGN.md 7.13). A label is matched
// against the byte strings of the map's chunks (scripts, names), which the engine and the END Editor
// read as Latin-1: its characters go back to those bytes, and a character no byte holds becomes '?'.
// A text is shown: every character of the Basic Multilingual Plane as it is; one above U+FFFF
// becomes U+FFFD, because the font code (FontCharsClass::Get_Char_Data) takes 16-bit characters on
// every platform (WideChar is 16 bits on Windows, 32 elsewhere), so all platforms show the same.
//============================================================================

void GameTextManager::initMapStrings(const std::vector<end_map::MapStringRow>& mapStringRows) {
    constexpr char32_t largestLabelCharacter = 0xFF;
    constexpr char32_t largestTextCharacter = 0xFFFF;
    constexpr char32_t replacementCharacter = 0xFFFD;

    m_mapTextCount = Int(mapStringRows.size()) + 500;
    m_mapStringInfo.assign(m_mapTextCount, StringInfo());

    Int listCount = 0;
    for (const end_map::MapStringRow& mapStringRow: mapStringRows) {
        AsciiString label;
        for (std::size_t offset = 0; offset < mapStringRow.label.size();) {
            const char32_t character = end_map::nextUtf8CodePoint(mapStringRow.label, offset);
            if (character <= largestLabelCharacter) {
                label.concat(Char(character));
            } else {
                label.concat('?');
            }
        }
        const Int length = label.getLength();
        if (length > m_maxLabelLen) {
            m_maxLabelLen = length;
        }

        UnicodeString text;
        for (std::size_t offset = 0; offset < mapStringRow.text.size();) {
            const char32_t character = end_map::nextUtf8CodePoint(mapStringRow.text, offset);
            if (character <= largestTextCharacter) {
                text.concat(WideChar(character));
            } else {
                text.concat(WideChar(replacementCharacter));
            }
        }
        if (TheLanguageFilter) {
            TheLanguageFilter->filterLine(text);
        }

        m_mapStringInfo.at(listCount).label = label;
        m_mapStringInfo.at(listCount).text = text;
        ++listCount;
    }

    buildMapStringLookUp();
}

//============================================================================
// *GameTextManager::fetch
//============================================================================

UnicodeString GameTextManager::fetch(const Char* label, Bool* exists) {
    DEBUG_ASSERTCRASH(m_initialized, ("String Manager has not been m_initialized"));

    if (m_stringInfo == nullptr) {
        if (exists) {
            *exists = FALSE;
        }
        return m_failed;
    }

    StringLookUp* lookUp;
    StringLookUp key;
    AsciiString labelString = label;
    key.info = nullptr;
    key.label = &labelString;

    // GeneralsX @bugfix UnicodeApocalypse 10/09/2026 Data\Patch.str is an override patch: it must win over the base
    // CSF for any key it redefines, not just fill in keys the CSF is missing. Check it before the base table.
    if (m_patchStringLUT && m_patchTextCount) {
        lookUp =
            (StringLookUp*)bsearch(&key, (void*)m_patchStringLUT, m_patchTextCount, sizeof(StringLookUp), compareLUT);
    } else {
        lookUp = nullptr;
    }

    if (lookUp == nullptr) {
        lookUp = static_cast<StringLookUp*>(bsearch(&key, m_stringLUT, m_textCount, sizeof(StringLookUp), compareLUT));
    }

    if (lookUp == nullptr && !m_mapStringLUT.empty()) {
        lookUp = (StringLookUp*)
            bsearch(&key, (void*)m_mapStringLUT.data(), m_mapStringLUT.size(), sizeof(StringLookUp), compareLUT);
    }

    // GeneralsX @bugfix BenderAI 22/05/2026 Fallback to lower-priority CSF when override tables are incomplete.
    if (lookUp == nullptr && m_fallbackStringLUT && m_fallbackTextCount) {
        lookUp = (StringLookUp*)
            bsearch(&key, (void*)m_fallbackStringLUT, m_fallbackTextCount, sizeof(StringLookUp), compareLUT);
    }

    if (lookUp == nullptr) {
        // GeneralsX @feature fbraz3 14/10/2026 Fallback strings for GeneralsX GUI
        if (stricmp(label, "GUI:GeneralsXOptions") == 0 || stricmp(label, "GUI:GeneralsX") == 0 ||
            stricmp(label, "GeneralsX Options") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            static UnicodeString s_gxOptions(L"GENERALSX");
            return s_gxOptions;
        }

        // GeneralsX @feature fnc12 10/12/2026 Also the Options menu's button to this window, and in Russian when EA's
        // own menu text is (GameClient/EndMenuText.h); the credit line at the bottom of the window.
        if (stricmp(label, "GUI:GeneralsXTitle") == 0 || stricmp(label, "GeneralsX Title") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            const EndMenuText endMenuText;
            static UnicodeString generalsXTitleRussian(std::wstring(endMenuText.generalsXOptions(true)).c_str());
            static UnicodeString generalsXTitle(std::wstring(endMenuText.generalsXOptions(false)).c_str());
            if (isEndMenuTextRussian()) {
                return generalsXTitleRussian;
            }
            return generalsXTitle;
        }

        if (stricmp(label, "GUI:GeneralsXCredit") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            const EndMenuText endMenuText;
            static UnicodeString generalsXCreditRussian(std::wstring(endMenuText.generalsXCredit(true)).c_str());
            static UnicodeString generalsXCredit(std::wstring(endMenuText.generalsXCredit(false)).c_str());
            if (isEndMenuTextRussian()) {
                return generalsXCreditRussian;
            }
            return generalsXCredit;
        }

        // GeneralsX @feature fnc12 07/12/2026 END online: the main menu's button and its dialogs (owner's wording).
        // GeneralsX @bugfix fnc12 09/12/2026 In capitals like EA's menu buttons next to it (GameClient/EndMenuText.h).
        if (stricmp(label, "GUI:EndOnlineLobby") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            const EndMenuText endMenuText;
            static UnicodeString endOnlineLobbyRussian(std::wstring(endMenuText.onlineLobby(true)).c_str());
            static UnicodeString endOnlineLobby(std::wstring(endMenuText.onlineLobby(false)).c_str());
            return isEndMenuTextRussian() ? endOnlineLobbyRussian : endOnlineLobby;
        }

        // GeneralsX @feature fnc12 14/12/2026 The map dialog's tab of END's own maps (GameClient/MapListTabs.h).
        if (stricmp(label, "GUI:EndMaps") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            const EndMenuText endMenuText;
            static UnicodeString endMapsRussian(std::wstring(endMenuText.endMaps(true)).c_str());
            static UnicodeString endMaps(std::wstring(endMenuText.endMaps(false)).c_str());
            return isEndMenuTextRussian() ? endMapsRussian : endMaps;
        }

        // GeneralsX @feature fnc12 16/12/2026 "Author:" under the map dialog's preview (GameClient/MapInfoText.h).
        if (stricmp(label, "GUI:EndMapAuthor") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            const EndMenuText endMenuText;
            static UnicodeString mapAuthorRussian(std::wstring(endMenuText.mapAuthor(true)).c_str());
            static UnicodeString mapAuthor(std::wstring(endMenuText.mapAuthor(false)).c_str());
            if (isEndMenuTextRussian()) {
                return mapAuthorRussian;
            }
            return mapAuthor;
        }

        // END @feature fnc12 17/12/2026 After the name of a map of a newer END in the map lists (GameClient/MapUtil.h).
        if (stricmp(label, "GUI:EndMapNeedsNewerEnd") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            const EndMenuText endMenuText;
            static UnicodeString needsNewerEndRussian(std::wstring(endMenuText.mapNeedsNewerEnd(true)).c_str());
            static UnicodeString needsNewerEnd(std::wstring(endMenuText.mapNeedsNewerEnd(false)).c_str());
            if (isEndMenuTextRussian()) {
                return needsNewerEndRussian;
            }
            return needsNewerEnd;
        }

        if (stricmp(label, "GUI:SagePatchOptions") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            static UnicodeString s_spTitle(L"CAMERA & VISION OPTIONS (SAGEPATCH)");
            return s_spTitle;
        }

        if (stricmp(label, "GUI:DrawDistance") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            static UnicodeString s_drawDist(L"TERRAIN DRAW DISTANCE");
            return s_drawDist;
        }

        if (stricmp(label, "GUI:MaxCameraHeight") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            static UnicodeString s_zoomOut(L"MAXIMUM CAMERA HEIGHT (ZOOM OUT)");
            return s_zoomOut;
        }

        if (stricmp(label, "GUI:EnhancedGraphics") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            static UnicodeString s_gfxTitle(L"LIGHTING & GRAPHICS OPTIONS");
            return s_gfxTitle;
        }

        if (stricmp(label, "GUI:AdvancedShadows") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            static UnicodeString s_advShadows(L"Advanced Shadows (Skins, Projectiles, Props, Bridges)");
            return s_advShadows;
        }

        if (stricmp(label, "GUI:AdvancedLighting") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            static UnicodeString s_advLighting(L"Dynamic Lighting (Explosions, Vehicle Headlights)");
            return s_advLighting;
        }

        if (stricmp(label, "GUI:EnablePostProcessing") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            static UnicodeString s_postProc(L"Post-Processing (Bloom & HDR Effects)");
            return s_postProc;
        }

        // GeneralsX @feature fbraz3 20/11/2026 Label for Command+Left-Click-Drag map panning option
        if (stricmp(label, "GUI:CommandDragScroll") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            static UnicodeString s_cmdDragScroll(L"Command + Left-Click Drag to Pan Map (macOS)");
            return s_cmdDragScroll;
        }

        // GeneralsX @feature ClaudeCode 22/11/2026 Labels for the ultrawide options in the GeneralsX menu
        if (stricmp(label, "GUI:UltrawideHorPlus") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            static UnicodeString s_ultrawideHorPlus(L"Ultrawide Hor+ Camera");
            return s_ultrawideHorPlus;
        }

        if (stricmp(label, "GUI:UltrawideMaxFOV") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            static UnicodeString s_ultrawideMaxFOV(L"HOR+ MAX HORIZONTAL FOV");
            return s_ultrawideMaxFOV;
        }

        if (stricmp(label, "GUI:UltrawideUI") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            static UnicodeString s_ultrawideUI(L"Centered 16:9 Menus and HUD on Ultrawide (Requires Restart)");
            return s_ultrawideUI;
        }

        // GeneralsX @feature fnc12 03/12/2026 Label for the replay archive option in the GeneralsX menu
        if (stricmp(label, "GUI:ArchiveReplays") == 0) {
            if (exists) {
                *exists = TRUE;
            }
            static UnicodeString s_archiveReplays(L"Archive Every Replay (Keep a Copy in ArchivedReplays)");
            return s_archiveReplays;
        }

        // string not found
        if (exists) {
            *exists = FALSE;
        }

        // See if we already have the missing string
        AsciiString missingLabel;
        missingLabel.format("MISSING: '%s'", label);
        UnicodeString missingString;
        missingString.translate(missingLabel);

        NoString* noString = m_noStringList;

        while (noString) {
            if (noString->text == missingString) {
                return missingString;
            }

            noString = noString->next;
        }

        //DEBUG_LOG(("*** MISSING:'%s' ***", label));
        // Remember file could have been altered at this point.
        noString = NEW NoString;
        noString->text = missingString;
        noString->next = m_noStringList;
        m_noStringList = noString;
        return noString->text;
    }
    if (exists) {
        *exists = TRUE;
    }
    return lookUp->info->text;
}

//============================================================================
// *GameTextManager::isEndMenuTextRussian
//============================================================================

Bool GameTextManager::isEndMenuTextRussian() {
    const EndMenuText endMenuText;
    return GetRegistryLanguage().compareNoCase("russian") == 0 || endMenuText.isRussianText(fetch("GUI:Network").str());
}

//============================================================================
// *GameTextManager::fetch
//============================================================================

UnicodeString GameTextManager::fetch(AsciiString label, Bool* exists) {
    return fetch(label.str(), exists);
}

//============================================================================
// *GameTextManager::fetchFormat
//============================================================================

UnicodeString GameTextManager::fetchFormat(const Char* label, ...) {
    Bool exists;
    UnicodeString str = fetch(label, &exists);
    if (exists) {
        UnicodeString strFormat;

        va_list args;
        va_start(args, label);
        strFormat.format_va(str.str(), args);
        va_end(args);

        str = strFormat;
    }
    return str;
}

//============================================================================
// GameTextManager::fetchOrSubstitute
//============================================================================

UnicodeString GameTextManager::fetchOrSubstitute(const Char* label, const WideChar* substituteText) {
    Bool exists;
    UnicodeString str = fetch(label, &exists);
    if (!exists) {
        str = substituteText;
    }
    return str;
}

//============================================================================
// GameTextManager::fetchOrSubstituteFormat
//============================================================================

UnicodeString GameTextManager::fetchOrSubstituteFormat(const Char* label, const WideChar* substituteFormat, ...) {
    va_list args;
    va_start(args, substituteFormat);
    UnicodeString str = fetchOrSubstituteFormatVA(label, substituteFormat, args);
    va_end(args);

    return str;
}

//============================================================================
// GameTextManager::fetchOrSubstituteFormatVA
//============================================================================

UnicodeString
GameTextManager::fetchOrSubstituteFormatVA(const Char* label, const WideChar* substituteFormat, va_list args) {
    Bool exists;
    UnicodeString str = fetch(label, &exists);
    if (exists) {
        UnicodeString strFormat;
        strFormat.format_va(strFormat.str(), args);
        str = strFormat;
    } else {
        str.format_va(substituteFormat, args);
    }

    return str;
}

//============================================================================
// GameTextManager::getStringsWithLabelPrefix
//============================================================================

AsciiStringVec& GameTextManager::getStringsWithLabelPrefix(AsciiString label) {
    m_asciiStringVec.clear();
    if (m_stringLUT) {
        for (int i = 0; i < m_textCount; ++i) {
            if (strstr(m_stringLUT[i].label->str(), label.str()) == m_stringLUT[i].label->str()) {
                // GeneralsX @bugfix UnicodeApocalypse 10/09/2026 Skip labels the patch overrides; the patch loop below adds them instead, so each label is returned once.
                if (lookUpTableContainsLabel(m_patchStringLUT, m_patchTextCount, *m_stringLUT[i].label)) {
                    continue;
                }
                m_asciiStringVec.push_back(*m_stringLUT[i].label);
            }
        }
    }
    for (const StringLookUp& mapStringLookUp: m_mapStringLUT) {
        if (strstr(mapStringLookUp.label->str(), label.str()) == mapStringLookUp.label->str()) {
            m_asciiStringVec.push_back(*mapStringLookUp.label);
        }
    }
    // GeneralsX @bugfix UnicodeApocalypse 10/09/2026 Include patch-only labels so consumers like WorldBuilder can discover them.
    if (m_patchStringLUT) {
        for (int i = 0; i < m_patchTextCount; ++i) {
            if (strstr(m_patchStringLUT[i].label->str(), label.str()) == m_patchStringLUT[i].label->str()) {
                m_asciiStringVec.push_back(*m_patchStringLUT[i].label);
            }
        }
    }
    return m_asciiStringVec;
}

//============================================================================
// GameTextManager::readLine
//============================================================================

Bool GameTextManager::readLine(char* buffer, Int max, File* file) {
    Bool ok = FALSE;

    while (max && file->read(buffer, 1) == 1) {
        ok = TRUE;

        if (*buffer == '\n') {
            break;
        }

        buffer++;
        max--;
    }

    *buffer = 0;

    return ok;
}

//============================================================================
// GameTextManager::readChar
//============================================================================

Char GameTextManager::readChar(File* file) {
    Char ch;

    if (file->read(&ch, 1) == 1) {
        return ch;
    }

    return 0;
}

//============================================================================
// compareLUT
//============================================================================

static int __cdecl compareLUT(const void* i1, const void* i2) {
    StringLookUp* lut1 = (StringLookUp*)i1;
    StringLookUp* lut2 = (StringLookUp*)i2;

    return stricmp(lut1->label->str(), lut2->label->str());
}

//============================================================================
// buildSortedLUT
//============================================================================

static StringLookUp* buildSortedLUT(StringInfo* info, Int count) {
    if (count <= 0) {
        return nullptr;
    }

    StringLookUp* lut = NEW StringLookUp[count];

    if (lut == nullptr) {
        return nullptr;
    }

    for (Int i = 0; i < count; i++) {
        lut[i].info = &info[i];
        lut[i].label = &info[i].label;
    }

    qsort(lut, count, sizeof(StringLookUp), compareLUT);

    return lut;
}

//============================================================================
// lookUpTableContainsLabel
//============================================================================

static Bool lookUpTableContainsLabel(StringLookUp* lut, Int count, const AsciiString& label) {
    if (!lut || count <= 0) {
        return FALSE;
    }

    StringLookUp key;
    AsciiString lb = label;
    key.info = nullptr;
    key.label = &lb;

    return bsearch(&key, (void*)lut, count, sizeof(StringLookUp), compareLUT) != nullptr;
}
