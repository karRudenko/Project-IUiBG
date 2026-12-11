#include "editor.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <thread>
#include <type_traits>

#include "pipeline.hpp"

namespace p29 {
namespace {

template <class F>
void parallelRows(int rows, uint64_t pixels, F f) {
    unsigned n = std::thread::hardware_concurrency();
    if (n == 0) n = 1;
    if (pixels < 200000 || rows < 2) n = 1;
    n = std::min<unsigned>(n, rows);
    if (n <= 1) { f(0, rows); return; }
    std::vector<std::thread> th;
    for (unsigned i = 0; i < n; ++i) {
        int y0 = static_cast<int>(static_cast<uint64_t>(rows) * i / n);
        int y1 = static_cast<int>(static_cast<uint64_t>(rows) * (i + 1) / n);
        th.emplace_back([=] { f(y0, y1); });
    }
    for (auto& t : th) t.join();
}

inline uint8_t toByte(double v) { return static_cast<uint8_t>(std::floor(clamp255(v) + 0.5)); }

// Uśrednianie powierzchniowe
template <class T>
Raster<T> makeThumbnail(const Raster<uint8_t>& src, int tw, int th) {
    Raster<T> out(tw, th);
    const double sx = static_cast<double>(src.w) / tw, sy = static_cast<double>(src.h) / th;
    parallelRows(th, static_cast<uint64_t>(src.w) * src.h, [&](int y0, int y1) {
        for (int y = y0; y < y1; ++y) {
            const double a0 = y * sy, a1 = (y + 1) * sy;
            for (int x = 0; x < tw; ++x) {
                const double b0 = x * sx, b1 = (x + 1) * sx;
                double acc[3] = {0, 0, 0}, wsum = 0;
                const int iy1 = std::min(src.h, static_cast<int>(std::ceil(a1)));
                const int ix1 = std::min(src.w, static_cast<int>(std::ceil(b1)));
                for (int iy = static_cast<int>(a0); iy < iy1; ++iy) {
                    const double wy = std::min<double>(iy + 1, a1) - std::max<double>(iy, a0);
                    for (int ix = static_cast<int>(b0); ix < ix1; ++ix) {
                        const double wx = std::min<double>(ix + 1, b1) - std::max<double>(ix, b0);
                        const double w = wx * wy;
                        const uint8_t* p = src.px(ix, iy);
                        acc[0] += w * p[0]; acc[1] += w * p[1]; acc[2] += w * p[2];
                        wsum += w;
                    }
                }
                T* o = out.px(x, y);
                for (int c = 0; c < 3; ++c) {
                    double v = acc[c] / wsum;
                    if constexpr (std::is_same_v<T, uint8_t>) o[c] = toByte(v);
                    else o[c] = static_cast<float>(v);
                }
            }
        }
    });
    return out;
}

inline int binOf(double v) { return std::min(255, static_cast<int>(clamp255(v) + 0.5)); }
inline void addToHist(Histogram& h, const double v[3]) {
    int r = binOf(v[0]), g = binOf(v[1]), b = binOf(v[2]);
    ++h.bins[0][r]; ++h.bins[1][g]; ++h.bins[2][b];
    ++h.bins[3][binOf(0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2])];
    ++h.pixels;
}

}  // namespace

struct Editor::Impl {
    Raster<uint8_t> orig;
    Raster<float> origF;  
    Raster<uint8_t> thumb8;
    Raster<float> thumbF;
    int thumbMax = 512;
    ViewMode mode = ViewMode::Thumbnail;
    Precision prec = Precision::Integer8;
    Rect crop{0, 0, 512, 512};
    Adjustments adj;
    mutable std::atomic<uint64_t> processed{0};

    bool isFloat() const { return prec == Precision::Float32; }

    void rebuildThumb() {
        thumb8 = {}; thumbF = {};
        if (orig.empty()) return;
        const double s = std::min(1.0, static_cast<double>(thumbMax) / std::max(orig.w, orig.h));
        const int tw = std::max(1, static_cast<int>(std::lround(orig.w * s)));
        const int th = std::max(1, static_cast<int>(std::lround(orig.h * s)));
        if (isFloat()) thumbF = makeThumbnail<float>(orig, tw, th);
        else thumb8 = makeThumbnail<uint8_t>(orig, tw, th);
    }
    void rebuildFloatSource() {
        origF = {};
        if (!isFloat() || orig.empty()) return;
        origF = Raster<float>(orig.w, orig.h);
        for (size_t i = 0; i < orig.d.size(); ++i) origF.d[i] = static_cast<float>(orig.d[i]);
    }
    void clampCrop() {
        if (orig.empty()) return;
        crop.w = std::clamp(crop.w, 1, orig.w);
        crop.h = std::clamp(crop.h, 1, orig.h);
        crop.x = std::clamp(crop.x, 0, orig.w - crop.w);
        crop.y = std::clamp(crop.y, 0, orig.h - crop.h);
    }

    // Przetwarza prostokąt r -> RGBA
    template <class T>
    RgbaImage renderRect(const Raster<T>& src, Rect r) const {
        RgbaImage out;
        out.w = r.w; out.h = r.h;
        out.rgba.resize(static_cast<size_t>(r.w) * r.h * 4);
        PixelProcessor proc(adj, !std::is_same_v<T, float>);
        parallelRows(r.h, static_cast<uint64_t>(r.w) * r.h, [&](int y0, int y1) {
            for (int y = y0; y < y1; ++y) {
                const T* in = src.px(r.x, r.y + y);
                uint8_t* o = &out.rgba[static_cast<size_t>(y) * r.w * 4];
                for (int x = 0; x < r.w; ++x, in += 3, o += 4) {
                    double v[3];
                    if constexpr (std::is_same_v<T, float>) proc.fromF(in, v);
                    else proc.fromU8(in, v);
                    o[0] = toByte(v[0]); o[1] = toByte(v[1]); o[2] = toByte(v[2]); o[3] = 255;
                }
            }
        });
        processed = static_cast<uint64_t>(r.w) * r.h;
        return out;
    }

    template <class T>
    Histogram histRect(const Raster<T>& src, Rect r, bool processedPixels) const {
        Histogram total;
        std::mutex mtx;
        PixelProcessor proc(adj, !std::is_same_v<T, float>);
        parallelRows(r.h, static_cast<uint64_t>(r.w) * r.h, [&](int y0, int y1) {
            Histogram local;
            for (int y = y0; y < y1; ++y) {
                const T* in = src.px(r.x, r.y + y);
                for (int x = 0; x < r.w; ++x, in += 3) {
                    double v[3];
                    if (processedPixels) {
                        if constexpr (std::is_same_v<T, float>) proc.fromF(in, v);
                        else proc.fromU8(in, v);
                    } else { v[0] = in[0]; v[1] = in[1]; v[2] = in[2]; }
                    addToHist(local, v);
                }
            }
            std::lock_guard<std::mutex> lk(mtx);
            total.merge(local);
        });
        processed = static_cast<uint64_t>(r.w) * r.h;
        return total;
    }
};

Editor::Editor() : p_(std::make_unique<Impl>()) {}
Editor::~Editor() = default;
Editor::Editor(Editor&&) noexcept = default;
Editor& Editor::operator=(Editor&&) noexcept = default;

bool Editor::loadRgba8(int w, int h, const uint8_t* rgba) {
    if (w <= 0 || h <= 0 || !rgba) return false;
    Raster<uint8_t> r(w, h);
    for (size_t i = 0, n = static_cast<size_t>(w) * h; i < n; ++i) {
        r.d[i * 3] = rgba[i * 4]; r.d[i * 3 + 1] = rgba[i * 4 + 1]; r.d[i * 3 + 2] = rgba[i * 4 + 2];
    }
    p_->orig = std::move(r);
    p_->rebuildFloatSource();
    p_->rebuildThumb();
    p_->clampCrop();
    return true;
}
bool Editor::loadRgb8(int w, int h, const uint8_t* rgb) {
    if (w <= 0 || h <= 0 || !rgb) return false;
    Raster<uint8_t> r(w, h);
    std::copy(rgb, rgb + static_cast<size_t>(w) * h * 3, r.d.begin());
    p_->orig = std::move(r);
    p_->rebuildFloatSource();
    p_->rebuildThumb();
    p_->clampCrop();
    return true;
}
bool Editor::hasImage() const { return !p_->orig.empty(); }
int Editor::imageWidth() const { return p_->orig.w; }
int Editor::imageHeight() const { return p_->orig.h; }

void Editor::setViewMode(ViewMode m) { p_->mode = m; }
ViewMode Editor::viewMode() const { return p_->mode; }
void Editor::setPrecision(Precision pr) {
    if (pr == p_->prec) return;
    p_->prec = pr;
    if (pr == Precision::Integer8) p_->origF = {};
    p_->rebuildFloatSource();
    p_->rebuildThumb();
}
Precision Editor::precision() const { return p_->prec; }

void Editor::setThumbnailMaxSize(int m) {
    p_->thumbMax = std::max(1, m);
    p_->rebuildThumb();
}
int Editor::thumbnailWidth() const { return p_->isFloat() ? p_->thumbF.w : p_->thumb8.w; }
int Editor::thumbnailHeight() const { return p_->isFloat() ? p_->thumbF.h : p_->thumb8.h; }

void Editor::setCrop(int x, int y, int w, int h) { p_->crop = {x, y, w, h}; p_->clampCrop(); }
void Editor::setCropSize(int w, int h) { p_->crop.w = w; p_->crop.h = h; p_->clampCrop(); }
void Editor::setCropPosition(int x, int y) { p_->crop.x = x; p_->crop.y = y; p_->clampCrop(); }
void Editor::setCropPositionNormalized(double fx, double fy) {
    if (p_->orig.empty()) return;
    fx = std::clamp(fx, 0.0, 1.0); fy = std::clamp(fy, 0.0, 1.0);
    p_->clampCrop();
    p_->crop.x = static_cast<int>(std::lround(fx * (p_->orig.w - p_->crop.w)));
    p_->crop.y = static_cast<int>(std::lround(fy * (p_->orig.h - p_->crop.h)));
}
Rect Editor::crop() const { return p_->crop; }

const Adjustments& Editor::adjustments() const { return p_->adj; }
void Editor::setAdjustments(const Adjustments& a) { p_->adj = a; }
Adjustments& Editor::mutableAdjustments() { return p_->adj; }

RgbaImage Editor::render() const {
    if (!hasImage()) return {};
    if (p_->mode == ViewMode::Thumbnail) {
        if (p_->isFloat()) return p_->renderRect(p_->thumbF, {0, 0, p_->thumbF.w, p_->thumbF.h});
        return p_->renderRect(p_->thumb8, {0, 0, p_->thumb8.w, p_->thumb8.h});
    }
    if (p_->isFloat()) return p_->renderRect(p_->origF, p_->crop);
    return p_->renderRect(p_->orig, p_->crop);
}

uint64_t Editor::lastProcessedPixels() const { return p_->processed; }

Histogram Editor::thumbnailHistogram() const {
    if (!hasImage()) return {};
    if (p_->isFloat()) return p_->histRect(p_->thumbF, {0, 0, p_->thumbF.w, p_->thumbF.h}, true);
    return p_->histRect(p_->thumb8, {0, 0, p_->thumb8.w, p_->thumb8.h}, true);
}

Histogram Editor::fullHistogram(bool processed) const {
    if (!hasImage()) return {};
    Rect all{0, 0, p_->orig.w, p_->orig.h};
    if (p_->isFloat()) return p_->histRect(p_->origF, all, processed);
    return p_->histRect(p_->orig, all, processed);
}

RgbaImage Editor::renderFullForExport() const {
    if (!hasImage()) return {};
    Rect all{0, 0, p_->orig.w, p_->orig.h};
    if (p_->isFloat()) return p_->renderRect(p_->origF, all);
    return p_->renderRect(p_->orig, all);
}

}  // namespace p29
