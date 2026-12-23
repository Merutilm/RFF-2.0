//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>
#include <vector>

namespace merutilm::rff2 {

    /**
     * Lossless compression of the arrays which have 8-byte elements, such as double or uint64_t. <br/>
     * Each array is divided into 8 planes, and the plane i consists of the i-th byte (from the lowest) of all elements.
     * The plane is compressed as a grayscale PNG image of the given width, because the adjacent pixels are similar.
     * If all bytes of the plane are zero, it is empty.
     */
    struct BytePlaneCodec {
        using Plane = std::vector<unsigned char>;

        static constexpr size_t PLANES_PER_ARRAY = sizeof(uint64_t);

        BytePlaneCodec() = delete;

        /**
         * @param arrays the lengths can be different. The remaining part of the last row is filled with zero.
         * @param width width of the images
         * @return the planes of each array in order, or empty if it is failed
         */
        [[nodiscard]] static std::optional<std::vector<Plane>>
        encode(std::span<const std::span<const std::byte>> arrays, uint32_t width);

        /**
         * @param planes result of encode()
         * @param arrays must be filled with zero, and the lengths must be the same as the original.
         * @param width width of the images
         * @return false if the planes are corrupted
         */
        [[nodiscard]] static bool decode(std::span<const Plane> planes, std::span<const std::span<std::byte>> arrays,
                                         uint32_t width);

        /**
         * Checks only the image size without decompressing, to avoid allocating a wrong size from a corrupted file.
         * @param elements the number of elements of the original array
         */
        [[nodiscard]] static bool isSizeMatched(std::span<const Plane> planes, size_t elements, uint32_t width);

    private:
        [[nodiscard]] static size_t getHeight(size_t elements, uint32_t width);

        /** @return false if it is failed */
        [[nodiscard]] static bool encodePlane(std::span<const std::byte> array, size_t byteIndex, uint32_t width,
                                              Plane &result);

        /** @return false if it is failed */
        [[nodiscard]] static bool decodePlane(const Plane &plane, std::span<std::byte> array, size_t byteIndex,
                                              uint32_t width);

        /**
         * Calls the function for each plane in parallel.
         * @param func it receives the index of the plane, and returns false if it is failed
         * @return true if all of them are succeeded
         */
        template<typename Func> requires std::is_invocable_r_v<bool, Func, size_t>
        [[nodiscard]] static bool dispatch(size_t planes, Func &&func);
    };
} // namespace merutilm::rff2
