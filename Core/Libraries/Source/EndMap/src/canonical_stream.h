#pragma once

// The canonical content stream of a map (ContentDigester, content_digester.h, says what it is),
// handed piece by piece to a sink with add(std::string_view), so it is never built in memory.

#include "canonical_value_tag.h"
#include "end_map/map_content.h"

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

namespace end_map {

    class CanonicalStream {
      public:
        template<class Sink>
        void write(const MapContent& mapContent, Sink& sink) const {
            writeInteger(sink, mapContent.mapInfo.formatVersion);

            writeTable(sink, "map_info", 1);
            writeInteger(sink, mapContent.mapInfo.id);
            writeInteger(sink, mapContent.mapInfo.formatVersion);
            writeInteger(sink, mapContent.mapInfo.game);
            writeInteger(sink, mapContent.mapInfo.converterVersion);

            writeTable(sink, "map_chunks", 1);
            writeInteger(sink, mapContent.mapChunks.id);
            writeBlob(sink, mapContent.mapChunks.bytes);

            writeTable(sink, "map_ini", mapContent.mapIni.size());
            for (const auto& mapIniRow: mapContent.mapIni) {
                writeInteger(sink, mapIniRow.position);
                writeText(sink, mapIniRow.name);
                writeBlob(sink, mapIniRow.text);
            }

            writeTable(sink, "map_strings", mapContent.mapStrings.size());
            for (const auto& mapStringRow: mapContent.mapStrings) {
                writeInteger(sink, mapStringRow.position);
                writeText(sink, mapStringRow.label);
                writeText(sink, mapStringRow.text);
            }

            writeTable(sink, "map_files", mapContent.mapFiles.size());
            for (const auto& mapFileRow: mapContent.mapFiles) {
                writeText(sink, mapFileRow.name);
                writeBlob(sink, mapFileRow.bytes);
            }

            writeTable(sink, "trigger_categories", mapContent.triggerCategories.size());
            for (const auto& triggerCategoryRow: mapContent.triggerCategories) {
                writeInteger(sink, triggerCategoryRow.position);
                writeText(sink, triggerCategoryRow.name);
            }

            writeTable(sink, "trigger_variables", mapContent.triggerVariables.size());
            for (const auto& triggerVariableRow: mapContent.triggerVariables) {
                writeInteger(sink, triggerVariableRow.position);
                writeText(sink, triggerVariableRow.name);
                writeText(sink, triggerVariableRow.type);
                writeText(sink, triggerVariableRow.initialValue);
            }

            writeTable(sink, "triggers", mapContent.triggers.size());
            for (const auto& triggerRow: mapContent.triggers) {
                writeInteger(sink, triggerRow.position);
                writeText(sink, triggerRow.name);
                writeText(sink, triggerRow.category);
                writeInteger(sink, triggerRow.enabled ? 1 : 0);
                writeInteger(sink, triggerRow.initiallyOn ? 1 : 0);
                writeText(sink, triggerRow.text);
            }

            writeTable(sink, "predefined_initials", mapContent.predefinedInitials.size());
            for (const auto& predefinedInitialRow: mapContent.predefinedInitials) {
                writeInteger(sink, predefinedInitialRow.position);
                writeText(sink, predefinedInitialRow.variable);
                writeText(sink, predefinedInitialRow.value);
            }
        }

      private:
        template<class Sink>
        static void writeHeader(Sink& sink, CanonicalValueTag canonicalValueTag, std::uint32_t length) {
            std::array<char, 5> header{};
            header.at(0) = char(canonicalValueTag);
            for (std::size_t index = 0; index < 4; ++index) {
                header.at(1 + index) = char((length >> (8 * index)) & 0xFF);
            }
            sink.add(std::string_view(header.data(), header.size()));
        }

        template<class Sink>
        static void writeInteger(Sink& sink, std::int64_t value) {
            writeHeader(sink, CanonicalValueTag::integer, 8);
            const auto bits = std::uint64_t(value);
            std::array<char, 8> bytes{};
            for (std::size_t index = 0; index < 8; ++index) {
                bytes.at(index) = char((bits >> (8 * index)) & 0xFF);
            }
            sink.add(std::string_view(bytes.data(), bytes.size()));
        }

        template<class Sink>
        static void writeText(Sink& sink, std::string_view text) {
            writeHeader(sink, CanonicalValueTag::text, std::uint32_t(text.size()));
            sink.add(text);
        }

        template<class Sink>
        static void writeBlob(Sink& sink, const std::vector<char>& bytes) {
            writeHeader(sink, CanonicalValueTag::blob, std::uint32_t(bytes.size()));
            sink.add(std::string_view(bytes.data(), bytes.size()));
        }

        template<class Sink>
        static void writeTable(Sink& sink, std::string_view name, std::size_t rowCount) {
            writeText(sink, name);
            writeInteger(sink, std::int64_t(rowCount));
        }
    };
}
