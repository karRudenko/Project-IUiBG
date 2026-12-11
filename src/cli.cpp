// Demo CLI backendu: ./p29_cli in.ppm out.ppm [opcje]
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "editor.hpp"
#include "ppm.hpp"

using namespace p29;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::puts("uzycie: p29_cli in.ppm out.ppm [--float] [--crop x y w h] [--gamma g] [--brightness b]\n"
                  "[--contrast c] [--levels lo hi] [--range all|dark|mid|bright] [--hist] [--full]\n"
                  "[--r|--g|--b]  (kolejne parametry dotycza tylko wskazanego kanalu)\n"
                  "domyslnie: miniaturka; --crop wlacza tryb wycinka; --full eksportuje caly obraz");
        return 1;
    }
    int w, h;
    std::vector<uint8_t> rgb;
    if (!readPpm(argv[1], w, h, rgb)) { std::fprintf(stderr, "blad odczytu PPM (P6, 255)\n"); return 1; }
    Editor ed;
    ed.loadRgb8(w, h, rgb.data());
    ChannelParams* target = &ed.mutableAdjustments().master;
    bool hist = false, full = false;
    for (int i = 3; i < argc; ++i) {
        std::string a = argv[i];
        auto num = [&](int k) { return std::atof(argv[i + k]); };
        if (a == "--float") ed.setPrecision(Precision::Float32);
        else if (a == "--crop") { ed.setViewMode(ViewMode::Crop); ed.setCrop(std::atoi(argv[i+1]), std::atoi(argv[i+2]), std::atoi(argv[i+3]), std::atoi(argv[i+4])); i += 4; }
        else if (a == "--gamma") { target->gamma = num(1); ++i; }
        else if (a == "--brightness") { target->brightness = num(1); ++i; }
        else if (a == "--contrast") { target->contrast = num(1); ++i; }
        else if (a == "--levels") { target->levelsLo = num(1); target->levelsHi = num(2); i += 2; }
        else if (a == "--r") target = &ed.mutableAdjustments().channel[0];
        else if (a == "--g") target = &ed.mutableAdjustments().channel[1];
        else if (a == "--b") target = &ed.mutableAdjustments().channel[2];
        else if (a == "--range") {
            std::string r = argv[++i];
            ed.mutableAdjustments().range = r == "dark" ? TonalRange::Shadows : r == "mid" ? TonalRange::Midtones : r == "bright" ? TonalRange::Highlights : TonalRange::All;
        } else if (a == "--hist") hist = true;
        else if (a == "--full") full = true;
    }
    RgbaImage img = full ? ed.renderFullForExport() : ed.render();
    if (!writePpmFromRgba(argv[2], img.w, img.h, img.rgba)) { std::fprintf(stderr, "blad zapisu\n"); return 1; }
    std::printf("zapisano %dx%d, przetworzono pikseli: %llu (obraz %dx%d)\n", img.w, img.h, static_cast<unsigned long long>(ed.lastProcessedPixels()), w, h);
    if (hist) {
        Histogram H = ed.fullHistogram();
        std::puts("bin,R,G,B,L");
        for (int i = 0; i < 256; ++i)
            std::printf("%d,%llu,%llu,%llu,%llu\n", i, (unsigned long long)H.bins[0][i], (unsigned long long)H.bins[1][i], (unsigned long long)H.bins[2][i], (unsigned long long)H.bins[3][i]);
    }
    return 0;
}
