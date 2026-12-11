#pragma once
#include <array>
#include <cstdint>

namespace p29 {

struct Histogram {
    std::array<std::array<uint64_t, 256>, 4> bins{};
    uint64_t pixels = 0;

    uint64_t maxCount(int channel) const {
        uint64_t m = 0;
        for (auto v : bins[channel]) m = v > m ? v : m;
        return m;
    }
    void merge(const Histogram& o) {
        for (int c = 0; c < 4; ++c)
            for (int i = 0; i < 256; ++i) bins[c][i] += o.bins[c][i];
        pixels += o.pixels;
    }
};

}  // namespace p29
