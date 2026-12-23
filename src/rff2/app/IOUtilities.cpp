//
// Created by Merutilm on 2025-06-08.
// Modified by Claude Opus 5.6 on 2026-12-24.
//

#include "IOUtilities.h"

#include <filesystem>
#include <numeric>
#include <nfd.hpp>

#include "../util/Utilities.h"


namespace merutilm::rff2 {
    std::unique_ptr<std::filesystem::path> IOUtilities::ioFileDialog(const std::string_view desc, const char type,
                                                                     const std::string_view extension) {

        NFD::UniquePath outPath;

        const nfdfilteritem_t filterItem[] = {
            { desc.data(), extension.data() }
        };

        nfdresult_t result;

        switch (type)
        {
            case OPEN_FILE:
                result = NFD::OpenDialog(
                    outPath,
                    filterItem,
                    1,
                    nullptr);
                break;

            case SAVE_FILE:
                result = NFD::SaveDialog(
                    outPath,
                    filterItem,
                    1,
                    nullptr,
                    nullptr);
                break;

            default:
                return nullptr;
        }

        if (result != NFD_OKAY)
            return nullptr;

        std::filesystem::path path(outPath.get());

        if (!path.has_extension())
            path.replace_extension(extension);

        return std::make_unique<std::filesystem::path>(std::move(path));
    }

    std::unique_ptr<std::filesystem::path> IOUtilities::ioDirectoryDialog() {
        NFD::UniquePath outPath;

        const nfdresult_t result = NFD::PickFolder(outPath);

        if (result != NFD_OKAY)
            return nullptr;

        return std::make_unique<std::filesystem::path>(outPath.get());
    }

    std::string IOUtilities::fileNameFormat(const unsigned int n, const std::string_view extension) {
        return std::format("{:04d}.{}", n, extension);
    }


    std::filesystem::path IOUtilities::generateFilename(const std::filesystem::path &dir, const std::string_view extension, uint32_t *cnt = nullptr) {
        const auto getPath = [&dir, extension](const uint32_t n) { return dir / fileNameFormat(n, extension); };
        uint32_t last = 0; // it always exists, or 0
        uint32_t next = 1; // it never exists after the first loop
        while (std::filesystem::exists(getPath(next))) {
            last = next;
            next *= 2;
        }
        while (next - last > 1) {
            const uint32_t middle = std::midpoint(last, next);
            (std::filesystem::exists(getPath(middle)) ? last : next) = middle;
        }
        if (cnt) *cnt = next;
        return getPath(next);
    }
}