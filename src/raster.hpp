// Podstawowe typy: raster RGB, prostokąt, obraz RGBA do wyświetlenia.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace p29 {

template <class T>
struct Raster {
    int w = 0, h = 0;
    std::vector<T> d;
    Raster() = default;
    Raster(int w_, int h_) : w(w_), h(h_), d(static_cast<size_t>(w_) * h_ * 3) {}
    bool empty() const { return w <= 0 || h <= 0; }
    const T* px(int x, int y) const { return &d[(static_cast<size_t>(y) * w + x) * 3]; }
    T* px(int x, int y) { return &d[(static_cast<size_t>(y) * w + x) * 3]; }
};

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
};

struct RgbaImage {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
};

}  // namespace p29
