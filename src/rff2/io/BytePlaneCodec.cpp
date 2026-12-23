//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#include "BytePlaneCodec.hpp"

#include <algorithm>
#include <atomic>
#include <cassert>
#include <thread>

#include "../parallel/ParallelDispatcher.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/imgcodecs.hpp"

namespace merutilm::rff2 {

    std::optional<std::vector<BytePlaneCodec::Plane>>
    BytePlaneCodec::encode(const std::span<const std::span<const std::byte>> arrays, const uint32_t width) {
        std::vector<Plane> planes(arrays.size() * PLANES_PER_ARRAY);
        const bool success = dispatch(planes.size(), [&](const size_t i) {
            return encodePlane(arrays[i / PLANES_PER_ARRAY], i % PLANES_PER_ARRAY, width, planes[i]);
        });
        return success ? std::optional(std::move(planes)) : std::nullopt;
    }

    bool BytePlaneCodec::decode(const std::span<const Plane> planes, const std::span<const std::span<std::byte>> arrays,
                                const uint32_t width) {
        assert(planes.size() == arrays.size() * PLANES_PER_ARRAY);
        return dispatch(planes.size(), [&](const size_t i) {
            return decodePlane(planes[i], arrays[i / PLANES_PER_ARRAY], i % PLANES_PER_ARRAY, width);
        });
    }

    bool BytePlaneCodec::isSizeMatched(const std::span<const Plane> planes, const size_t elements,
                                       const uint32_t width) {
        // PNG : signature(8), length(4), "IHDR"(4), width(4), height(4), and the integers are big-endian
        constexpr size_t WIDTH_OFFSET = 16;
        constexpr size_t HEIGHT_OFFSET = 20;
        constexpr size_t END_OFFSET = 24;
        const auto readInteger = [](const Plane &plane, const size_t offset) {
            size_t result = 0;
            for (size_t i = 0; i < sizeof(uint32_t); ++i) {
                result = result << 8 | plane[offset + i];
            }
            return result;
        };
        return std::ranges::all_of(planes, [&](const Plane &plane) {
            return plane.empty() ||
                   (plane.size() >= END_OFFSET && readInteger(plane, WIDTH_OFFSET) == width &&
                    readInteger(plane, HEIGHT_OFFSET) == getHeight(elements, width));
        });
    }

    size_t BytePlaneCodec::getHeight(const size_t elements, const uint32_t width) {
        return width == 0 ? 0 : (elements + width - 1) / width;
    }

    bool BytePlaneCodec::encodePlane(const std::span<const std::byte> array, const size_t byteIndex,
                                     const uint32_t width, Plane &result) {
        const size_t elements = array.size() / PLANES_PER_ARRAY;
        size_t firstNonZero = 0;
        while (firstNonZero < elements && array[firstNonZero * PLANES_PER_ARRAY + byteIndex] == std::byte{0}) {
            ++firstNonZero;
        }
        if (firstNonZero == elements)
            return true;

        cv::Mat image = cv::Mat::zeros(static_cast<int>(getHeight(elements, width)), static_cast<int>(width), CV_8UC1);
        for (size_t i = firstNonZero; i < elements; ++i) {
            image.data[i] = static_cast<unsigned char>(array[i * PLANES_PER_ARRAY + byteIndex]);
        }
        return cv::imencode(".png", image, result,
                            {cv::IMWRITE_PNG_COMPRESSION, 1, cv::IMWRITE_PNG_STRATEGY, cv::IMWRITE_PNG_STRATEGY_RLE});
    }

    bool BytePlaneCodec::decodePlane(const Plane &plane, const std::span<std::byte> array, const size_t byteIndex,
                                     const uint32_t width) {
        if (plane.empty())
            return true;

        const size_t elements = array.size() / PLANES_PER_ARRAY;
        const cv::Mat image = cv::imdecode(plane, cv::IMREAD_UNCHANGED);
        if (image.empty() || image.type() != CV_8UC1 || !image.isContinuous() ||
            static_cast<size_t>(image.cols) != width || static_cast<size_t>(image.rows) != getHeight(elements, width))
            return false;

        for (size_t i = 0; i < elements; ++i) {
            array[i * PLANES_PER_ARRAY + byteIndex] = static_cast<std::byte>(image.data[i]);
        }
        return true;
    }

    template<typename Func> requires std::is_invocable_r_v<bool, Func, size_t>
    bool BytePlaneCodec::dispatch(const size_t planes, Func &&func) {
        assert(planes <= UINT16_MAX);
        std::atomic success = true;
        auto process = [&](const SIMDChunk &chunk) {
            for (uint32_t i = 0; i < chunk.validLen; ++i) {
                try {
                    if (!func(chunk.data[i].x))
                        success = false;
                } catch (const std::exception &e) {
                    // the exception must not escape from the thread
                    vkh::logger::log_err("Cannot process the byte plane : {}", e.what());
                    success = false;
                }
            }
        };

        // it must not be interrupted by the fractal calculation, so uses its own state
        ParallelRenderState state;
        ParallelDispatcher(state, static_cast<uint16_t>(planes), 1, std::max(1u, std::thread::hardware_concurrency()),
                           1, std::move(process))
                .dispatch();
        return success;
    }
} // namespace merutilm::rff2
