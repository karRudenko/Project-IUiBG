// Minimalny odczyt/zapis PPM do demo CLI i testów.
#pragma once
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace p29 {

inline bool readPpm(const std::string& path, int& w, int& h, std::vector<uint8_t>& rgb) {
    std::ifstream f(path, std::ios::binary);
    std::string magic;
    int maxv = 0;
    if (!(f >> magic >> w >> h >> maxv) || magic != "P6" || maxv != 255 || w <= 0 || h <= 0) return false;
    f.get();
    rgb.resize(static_cast<size_t>(w) * h * 3);
    f.read(reinterpret_cast<char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
    return static_cast<size_t>(f.gcount()) == rgb.size();
}

inline bool writePpmFromRgba(const std::string& path, int w, int h, const std::vector<uint8_t>& rgba) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    f << "P6\n" << w << " " << h << "\n255\n";
    for (size_t i = 0, n = static_cast<size_t>(w) * h; i < n; ++i) f.write(reinterpret_cast<const char*>(&rgba[i * 4]), 3);
    return static_cast<bool>(f);
}

}  // namespace p29
