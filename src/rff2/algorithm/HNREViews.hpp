//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <memory>
#include <vector>

#include "../data/MPAData.hpp"
#include "../data/ReferenceData.hpp"
#include "HNREMPAView.hpp"
#include "HNREReferenceView.hpp"

namespace merutilm::rff2 {

    /**
     * Resources to calculate pixels, must not be shared between threads.
     * The number of segments can be large, so the views are created when they are used for the first time.
     */
    template<Number Num>
    class HNREViews {
        const ReferenceData<Num> &reference;
        const MPAData<Num> &mpa;
        std::vector<std::unique_ptr<HNREReferenceView<Num>>> referenceViews;
        std::vector<std::unique_ptr<HNREMPAView<Num>>> mpaViews;
        std::vector<complex<Num>> levelDc;
        std::vector<itt::ptb> levelBaseIterations;

    public:
        explicit HNREViews(const ReferenceData<Num> &reference, const MPAData<Num> &mpa) :
            reference(reference), mpa(mpa), referenceViews(reference.segmentCount()), mpaViews(reference.segmentCount()),
            levelDc(reference.hnreCount()), levelBaseIterations(reference.hnreCount()) {}

        [[nodiscard]] HNREReferenceView<Num> &referenceView(const size_t segment) {
            auto &view = referenceViews[segment];
            if (!view)
                view = std::make_unique<HNREReferenceView<Num>>(reference.hnreList[segment].makeReferenceView());
            return *view;
        }

        /** nullptr if the segment has no table. */
        [[nodiscard]] HNREMPAView<Num> *mpaView(const size_t segment) {
            const HNREMPAData<Num> &data = mpa.hnreList[segment];
            if (!data.pool)
                return nullptr;
            auto &view = mpaViews[segment];
            if (!view)
                view = std::make_unique<HNREMPAView<Num>>(data.makeMPAView());
            return view.get();
        }

        /** dc of the current pixel in the coordinate of each level. */
        [[nodiscard]] std::span<complex<Num>> dcs() { return levelDc; }

        /** Iterations of each level when the higher level was used last. */
        [[nodiscard]] std::span<itt::ptb> baseIterations() { return levelBaseIterations; }
    };
} // namespace merutilm::rff2
