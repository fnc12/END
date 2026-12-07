#include "end_model/cameo_cache.h"

#include "end_model/image_encoder.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>
#include <system_error>

namespace end_model {

    namespace {
        constexpr std::string_view sourcesHeader = "end-cameo-sources 1";

        // FNV-1a, 64 bits: enough to tell a changed request or file apart; nothing here is a secret.
        class Fnv1a {
          public:
            void add(std::string_view bytes) {
                for (const char byte: bytes) {
                    this->value ^= std::uint8_t(byte);
                    this->value *= 0x100000001B3ull;
                }
            }

            void add(std::uint32_t number) {
                char bytes[4];
                for (int k = 0; k < 4; ++k) {
                    bytes[k] = char((number >> (8 * k)) & 0xFF);
                }
                this->add(std::string_view(bytes, 4));
            }

            void add(float number) {
                std::uint32_t bits = 0;
                std::memcpy(&bits, &number, sizeof bits);
                this->add(bits);
            }

            std::string hex() const {
                char text[17];
                std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(this->value));
                return text;
            }

          private:
            std::uint64_t value = 0xCBF29CE484222325ull;
        };

        std::optional<std::string> readFile(const std::filesystem::path& path) {
            std::ifstream file(path, std::ios::binary);
            if (!file) {
                return std::nullopt;
            }
            return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        }

        // Written beside the entry, then renamed over it, so a reader never sees half a file.
        bool writeFile(const std::filesystem::path& path, std::string_view bytes) {
            std::filesystem::path temporary = path;
            temporary += ".tmp";
            {
                std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
                if (!file || !file.write(bytes.data(), std::streamsize(bytes.size()))) {
                    return false;
                }
            }
            std::error_code error;
            std::filesystem::rename(temporary, path, error);
            return !error;
        }
    }

    CameoCache::CameoCache(std::filesystem::path directory, const ModelFiles& modelFiles) :
        directory(std::move(directory)), modelFiles(modelFiles) {}

    std::optional<CameoPicture> CameoCache::find(const CameoRequest& cameoRequest,
                                                 const CameoRenderer& cameoRenderer) const {
        const auto sources = readFile(this->sourcesPath(cameoRequest, cameoRenderer));
        if (!sources) {
            return std::nullopt;
        }
        std::istringstream lines(*sources);
        std::string line;
        std::string digest;
        CameoPicture cameoPicture;
        if (!std::getline(lines, line) || line != sourcesHeader) {
            return std::nullopt;
        }
        if (!std::getline(lines, line) || line.rfind("digest ", 0) != 0) {
            return std::nullopt;
        }
        digest = line.substr(7);
        if (!std::getline(lines, line) || line.rfind("model_pixels ", 0) != 0) {
            return std::nullopt;
        }
        cameoPicture.modelPixels = std::size_t(std::strtoull(line.c_str() + 13, nullptr, 10));
        while (std::getline(lines, line)) {
            if (!line.empty()) {
                cameoPicture.sourcePaths.push_back(line);
            }
        }
        if (this->sourcesDigest(cameoPicture.sourcePaths) != digest) {
            return std::nullopt;
        }
        const auto pictureBytes = readFile(this->picturePath(cameoRequest, cameoRenderer));
        std::string error;
        if (!pictureBytes || !decodeTga(*pictureBytes, cameoPicture.image, error) ||
            cameoPicture.image.width != cameoRequest.width || cameoPicture.image.height != cameoRequest.height) {
            return std::nullopt;
        }
        return cameoPicture;
    }

    void CameoCache::store(const CameoRequest& cameoRequest,
                           const CameoRenderer& cameoRenderer,
                           const CameoPicture& cameoPicture) const {
        std::error_code error;
        std::filesystem::create_directories(this->directory, error);
        if (error) {
            return;  // no cache folder: the picture is drawn again next time, nothing else changes
        }
        std::string sources(sourcesHeader);
        sources += "\ndigest " + this->sourcesDigest(cameoPicture.sourcePaths);
        sources += "\nmodel_pixels " + std::to_string(cameoPicture.modelPixels) + "\n";
        for (const auto& path: cameoPicture.sourcePaths) {
            sources += path + "\n";
        }
        // The picture first: an entry is read only through its sources file.
        if (writeFile(this->picturePath(cameoRequest, cameoRenderer), ImageEncoder().tga(cameoPicture.image))) {
            writeFile(this->sourcesPath(cameoRequest, cameoRenderer), sources);
        }
    }

    std::filesystem::path CameoCache::picturePath(const CameoRequest& cameoRequest,
                                                  const CameoRenderer& cameoRenderer) const {
        return this->directory / (this->key(cameoRequest, cameoRenderer) + ".tga");
    }

    std::filesystem::path CameoCache::sourcesPath(const CameoRequest& cameoRequest,
                                                  const CameoRenderer& cameoRenderer) const {
        return this->directory / (this->key(cameoRequest, cameoRenderer) + ".sources");
    }

    std::string CameoCache::key(const CameoRequest& cameoRequest, const CameoRenderer& cameoRenderer) const {
        Fnv1a hash;
        hash.add(cameoRenderer.version());
        hash.add(std::uint32_t(cameoRequest.cameoModels.size()));
        for (const auto& cameoModel: cameoRequest.cameoModels) {
            hash.add(std::uint32_t(cameoModel.name.size()));
            hash.add(cameoModel.name);
            for (const float coordinate: cameoModel.offset) {
                hash.add(coordinate);
            }
            hash.add(cameoModel.scale);
        }
        hash.add(std::uint32_t(cameoRequest.hiddenSubObjects.size()));
        hash.add(cameoRequest.hiddenSubObjects);
        hash.add(cameoRequest.width);
        hash.add(cameoRequest.height);
        hash.add(cameoRequest.yaw);
        hash.add(cameoRequest.pitch);
        hash.add(cameoRequest.zoom);
        hash.add(cameoRequest.pan.at(0));
        hash.add(cameoRequest.pan.at(1));
        hash.add(std::uint32_t(cameoRequest.cameoBackground));
        hash.add(cameoRequest.groundHeight);
        for (const auto component: cameoRequest.houseColor) {
            hash.add(std::uint32_t(component));
        }
        return hash.hex();
    }

    std::string CameoCache::sourcesDigest(const std::vector<std::string>& sourcePaths) const {
        Fnv1a hash;
        std::string bytes;
        for (const auto& path: sourcePaths) {
            hash.add(std::uint32_t(path.size()));
            hash.add(path);
            if (this->modelFiles.read(path, bytes)) {
                hash.add(std::uint32_t(bytes.size()));
                hash.add(bytes);
            } else {
                hash.add(std::uint32_t(0xFFFFFFFFu));  // missing: a file appearing later changes the digest
            }
        }
        return hash.hex();
    }
}
