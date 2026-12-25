//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <cmath>
#include <vector>

#include "../../calc/fixed_point_complex.hpp"
#include "PrefixPlanner.hpp"

namespace merutilm::rff2 {

    /** The current position of the orbit. It must not be shared between threads. */
    struct OrbitCursor {
        fixed_point_complex z;
        complex<dex> an = complex<dex>::ONE; // dz / dz_1
        complex<dex> bn = complex<dex>::ONE; // dz / dc
        fixed_point_complex sum;
        std::array<fixed_point_decimal, fixed_point_util::TEMPS_COUNT> temps;

        explicit OrbitCursor(const fixed_point_complex &z1, const int64_t exp10) :
            z(z1), sum(0.0, 0.0, exp10), temps(fixed_point_util::create_temps(exp10)) {}

        /** Updates the derivatives, z must be moved after this. */
        void multiplyDerivatives(const complex<dex> &slope, const complex<dex> &offset) {
            an = (an * slope).try_normalized_value();
            bn = ((bn * slope).try_normalized_value() + offset).try_normalized_value();
        }
    };

    /**
     * The polynomial P(u), which is z_length of the orbit starting from z_1 = c + u.
     * If z_i is close to the origin, z_(i + length) = P(z_i^2).
     *
     * The variable is x = u / spacing, to keep the coefficients small. P is calculated at x = 0, 1, -1, 2, -2, ...,
     * and the polynomial passing through all of them is found.
     */
    class PrefixMap {
        static constexpr double MAX_X = 2;

        int64_t exp10;
        int64_t spacingExp2; // log2(spacing)
        fixed_point_complex inverseSpacing;
        std::vector<fixed_point_complex> coefficients; // P(x) at each node before the interpolation
        complex<dex> bn; // dP / dc if u is constant, it is almost the same regardless of u

    public:
        explicit PrefixMap(const PrefixMapPlan &plan, const int64_t exp10) :
            exp10(exp10),
            spacingExp2(static_cast<int64_t>(std::ceil(plan.logMaxInput * std::numbers::log2e * std::numbers::ln10))),
            inverseSpacing(dex(-spacingExp2, 1.0), dex::ZERO, exp10), coefficients(plan.nodeCount) {}

        [[nodiscard]] size_t getNodeCount() const { return coefficients.size(); }

        [[nodiscard]] fixed_point_complex createNodeInput(const size_t index) const {
            return fixed_point_complex(dex(spacingExp2, static_cast<double>(calcNode(index))), dex::ZERO, exp10);
        }

        /** @param cursor the end of the orbit starting from the node */
        void setNodeResult(const size_t index, OrbitCursor &&cursor) {
            coefficients[index] = std::move(cursor.z);
            if (index == 0)
                bn = cursor.bn;
        }

        /** Every result of the nodes must be set before this. */
        void interpolate() {
            calcDividedDifferences();
            expandNodes();
        }

        /**
         * Moves the cursor from z_i to z_(i + length).
         * @return false if z_i is not close enough to the origin
         */
        [[nodiscard]] bool jump(OrbitCursor &cursor, const uint32_t degree) const {
            auto &[z, cursorAn, cursorBn, sum, temps] = cursor;
            const auto z0 = static_cast<complex<dex>>(z);

            fixed_point_complex::sqr(z, z, temps);
            fixed_point_complex::mul(z, z, inverseSpacing, temps);
            const fixed_point_complex &x = z;
            const auto x0 = static_cast<complex<dex>>(x);
            if (x0.max() > dex(MAX_X))
                return false;

            // a_0 + x(a_1 + x(a_2 + ...)), and its derivative
            sum = coefficients[degree];
            complex<dex> slope = complex<dex>::ZERO;
            for (size_t i = degree; i > 0; --i) {
                slope = (slope * x0 + static_cast<complex<dex>>(sum)).try_normalized_value();
                fixed_point_complex::mul(sum, sum, x, temps);
                fixed_point_complex::add(sum, sum, coefficients[i - 1]);
            }
            std::swap(z, sum);

            // dP/dz = dP/dx * dx/du * du/dz
            slope = (slope * dex(-spacingExp2, 1.0) * z0 * dex(2)).try_normalized_value();
            cursor.multiplyDerivatives(slope, bn);
            return true;
        }

    private:
        /** 0, 1, -1, 2, -2, ... */
        [[nodiscard]] static int64_t calcNode(const size_t index) {
            const auto distance = static_cast<int64_t>((index + 1) / 2);
            return index % 2 == 1 ? distance : -distance;
        }

        /** The result is b_0 + b_1(x - x_0) + b_2(x - x_0)(x - x_1) + ... */
        void calcDividedDifferences() {
            for (size_t order = 1; order < coefficients.size(); ++order) {
                for (size_t i = coefficients.size() - 1; i >= order; --i) {
                    const int64_t distance = calcNode(i) - calcNode(i - order);
                    fixed_point_complex &value = coefficients[i];

                    fixed_point_complex::sub(value, value, coefficients[i - 1]);
                    fixed_point_complex::div(value, value, static_cast<uint64_t>(std::abs(distance)));
                    if (distance < 0)
                        value.neg();
                }
            }
        }

        /** The result is a_0 + a_1x + a_2x^2 + ... It can use the lower degree if x is smaller. */
        void expandNodes() {
            fixed_point_complex temp(0.0, 0.0, exp10);

            for (size_t order = coefficients.size() - 1; order > 0; --order) {
                const int64_t node = calcNode(order - 1);

                for (size_t i = order - 1; i + 1 < coefficients.size(); ++i) {
                    fixed_point_complex::mul(temp, coefficients[i + 1], static_cast<uint64_t>(std::abs(node)));
                    if (node > 0)
                        temp.neg();
                    fixed_point_complex::add(coefficients[i], coefficients[i], temp);
                }
            }
        }
    };
} // namespace merutilm::rff2
