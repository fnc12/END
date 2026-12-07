#include "cameo_maker.h"

#include "cameos/model_cameo_reader.h"
#include "end_model/cameo_renderer.h"
#include "end_model/image_encoder.h"
#include "game_files.h"

#include <cstdio>
#include <fstream>
#include <iterator>

namespace end_editor_tools {

    int CameoMaker::make(const std::vector<std::filesystem::path>& gameFolders,
                         const std::filesystem::path& iniPath,
                         const std::string& imageName,
                         const std::filesystem::path& outputPath) const {
        std::ifstream iniFile(iniPath, std::ios::binary);
        if (!iniFile) {
            std::fprintf(stderr, "cannot read %s\n", iniPath.string().c_str());
            return 1;
        }
        const std::string iniText{std::istreambuf_iterator<char>(iniFile), std::istreambuf_iterator<char>()};
        std::string error;
        const auto cameoRequest = end_editor::ModelCameoReader().read(iniText, imageName, error);
        if (!cameoRequest) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 1;
        }
        end_editor::GameFiles gameFiles;
        std::vector<std::string> warnings;
        if (!gameFiles.mount(gameFolders, warnings, error)) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 1;
        }
        const auto cameoPicture = end_model::CameoRenderer(gameFiles).render(*cameoRequest);
        const std::string png = end_model::ImageEncoder().png(cameoPicture.image);
        std::ofstream output(outputPath, std::ios::binary | std::ios::trunc);
        if (!output || !output.write(png.data(), std::streamsize(png.size()))) {
            std::fprintf(stderr, "cannot write %s\n", outputPath.string().c_str());
            return 1;
        }
        std::printf("cameo %s size=%ux%u model_pixels=%zu sources=%zu warnings=%zu\n",
                    imageName.c_str(),
                    cameoPicture.image.width,
                    cameoPicture.image.height,
                    cameoPicture.modelPixels,
                    cameoPicture.sourcePaths.size(),
                    cameoPicture.warnings.size());
        for (const auto& warning: cameoPicture.warnings) {
            std::printf("warning %s\n", warning.c_str());
        }
        return cameoPicture.modelPixels > 0 ? 0 : 3;
    }
}
