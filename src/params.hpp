// Parametry korekcji
#pragma once
#include <array>

namespace p29 {

enum class TonalRange { All, Shadows, Midtones, Highlights };

struct ChannelParams {
    double gamma = 1.0;     // > 0
    double brightness = 0.0;    // -255 .. 255
    double contrast = 1.0;      // >= 0
    double levelsLo = 0.0;     // 0 .. 255
    double levelsHi = 255.0;   // 0 .. 255

    bool isNeutral() const {
        return gamma == 1.0 && brightness == 0.0 && contrast == 1.0 && levelsLo == 0.0 && levelsHi == 255.0;
    }
};

// Parametry globalne działają na wszystkie kanały, a następnie parametry poszczególnych kanałów
struct Adjustments {
    ChannelParams master;
    std::array<ChannelParams, 3> channel;
    TonalRange range = TonalRange::All;

    bool isNeutral() const {
        return master.isNeutral() && channel[0].isNeutral() && channel[1].isNeutral() && channel[2].isNeutral();
    }
};

}  // namespace p29
