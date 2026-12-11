// Precyzyjna korekta gammy, jasności oraz kontrastu
#include <cstdint>
#include <memory>

#include "histogram.hpp"
#include "params.hpp"
#include "raster.hpp"

namespace p29 {

enum class ViewMode { Thumbnail, Crop };    // dwa tryby pracy
enum class Precision { Integer8, Float32 };     // reprezentacja całkowita / zmiennoprzecinkowa

class Editor {
public:
    Editor();
    ~Editor();
    Editor(Editor&&) noexcept;
    Editor& operator=(Editor&&) noexcept;

    // ---- wczytanie obrazu ----
    bool loadRgba8(int w, int h, const uint8_t* rgba);
    bool loadRgb8(int w, int h, const uint8_t* rgb);
    bool hasImage() const;
    int imageWidth() const;
    int imageHeight() const;

    // ---- tryb pracy i reprezentacja ----
    void setViewMode(ViewMode m);
    ViewMode viewMode() const;
    void setPrecision(Precision p);
    Precision precision() const;

    // ---- miniaturka ----
    void setThumbnailMaxSize(int maxDim);
    int thumbnailWidth() const;
    int thumbnailHeight() const;

    // ---- wycinek; współrzędne w pikselach oryginału, obcinane do obrazu ----
    void setCrop(int x, int y, int w, int h);
    void setCropSize(int w, int h);
    void setCropPosition(int x, int y);
    void setCropPositionNormalized(double fx, double fy);
    Rect crop() const;

    // ---- parametry korekcji ----
    const Adjustments& adjustments() const;
    void setAdjustments(const Adjustments& a);
    Adjustments& mutableAdjustments();

    // ---- renderowanie: tylko bieżący widok ----
    RgbaImage render() const;
    uint64_t lastProcessedPixels() const;

    // ---- histogramy ----
    // Histogram miniaturki po korekcie
    Histogram thumbnailHistogram() const;
    // Histogram całego zdjęcia
    // processed = true: po bieżącej korekcie, false: histogram oryginału
    Histogram fullHistogram(bool processed = true) const;

    // ---- eksport ----
    RgbaImage renderFullForExport() const;

private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};

}  // namespace p29
