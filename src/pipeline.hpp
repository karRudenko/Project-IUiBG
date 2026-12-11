// Rdzeń obliczeń: przetwarzanie pojedynczego piksela.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "params.hpp"

namespace p29 {

inline double clamp255(double v) { return v < 0.0 ? 0.0 : (v > 255.0 ? 255.0 : v); }
inline double quant(double v) { return std::floor(clamp255(v) + 0.5); }
inline double smoothstep(double a, double b, double x) {
    double t = std::min(1.0, std::max(0.0, (x - a) / (b - a)));
    return t * t * (3.0 - 2.0 * t);
}

// Waga (0..1) z jaką korekta wpływa na piksel o luminancji L.
inline double tonalWeight(TonalRange r, double L) {
    if (r == TonalRange::All) return 1.0;
    double t = L / 255.0;
    double sh = t < 0.5 ? 1.0 - smoothstep(0.0, 0.5, t) : 0.0;
    double hi = t >= 0.5 ? smoothstep(0.5, 1.0, t) : 0.0;
    switch (r) {
        case TonalRange::Shadows: return sh;
        case TonalRange::Highlights: return hi;
        default: return 1.0 - sh - hi;
    }
}

// Jeden zestaw parametrów. 
// quantize = true: po każdym etapie wynik jest zaokrąglany do liczby całkowitej 0..255.
// quantize = false: pełna precyzja double, bez pośrednich zaokrągleń i obcinania
inline double applyStages(double v, const ChannelParams& p, bool quantize) {
    const double lo = p.levelsLo;
    const double hi = std::max(p.levelsHi, lo + 1.0);
    v = (v - lo) * (255.0 / (hi - lo));
    if (quantize) v = quant(v);
    v = (v - 127.5) * p.contrast + 127.5;
    if (quantize) v = quant(v);
    v += p.brightness;
    if (quantize) v = quant(v);
    if (p.gamma != 1.0) {
        v = 255.0 * std::pow(clamp255(v) / 255.0, p.gamma);
        if (quantize) v = quant(v);
    }
    return v;
}

// Przetwarza piksel: korekta master -> korekta kanału -> wymieszanie wg zakresu tonalnego.
class PixelProcessor {
public:
    PixelProcessor(const Adjustments& a, bool integerMode) : a_(a), integer_(integerMode) {
        neutral_ = a.isNeutral();
        if (integer_ && !neutral_) {
            for (int c = 0; c < 3; ++c)
                for (int i = 0; i < 256; ++i)
                    lut_[c][i] = chain(i, c, true);
        }
    }

    void fromU8(const uint8_t* p, double out[3]) const {
        if (neutral_) {
            out[0] = p[0]; out[1] = p[1]; out[2] = p[2];
            return;
        }
        double adj[3] = {lut_[0][p[0]], lut_[1][p[1]], lut_[2][p[2]]};
        blend(p[0], p[1], p[2], adj, out);
    }
    void fromF(const float* p, double out[3]) const {
        if (neutral_) {
            out[0] = p[0]; out[1] = p[1]; out[2] = p[2];
            return;
        }
        double adj[3] = {chain(p[0], 0, false), chain(p[1], 1, false), chain(p[2], 2, false)};
        blend(p[0], p[1], p[2], adj, out);
    }

private:
    double chain(double v, int c, bool q) const {
        v = applyStages(v, a_.master, q);
        v = applyStages(v, a_.channel[c], q);
        return q ? quant(v) : clamp255(v);
    }
    void blend(double s0, double s1, double s2, const double adj[3], double out[3]) const {
        double w = 1.0;
        if (a_.range != TonalRange::All)
            w = tonalWeight(a_.range, 0.2126 * s0 + 0.7152 * s1 + 0.0722 * s2);
        const double s[3] = {s0, s1, s2};
        for (int i = 0; i < 3; ++i) {
            double v = s[i] + w * (adj[i] - s[i]);
            out[i] = integer_ ? quant(v) : clamp255(v);
        }
    }

    Adjustments a_;
    bool integer_;
    bool neutral_ = true;
    std::array<std::array<double, 256>, 3> lut_{};
};

}  // namespace p29
