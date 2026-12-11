#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "editor.hpp"

using namespace p29;

static int fails = 0, checks = 0;
#define CHECK(c) do { ++checks; if (!(c)) { ++fails; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)
#define NEAR(a, b, eps) CHECK(std::fabs((a) - (b)) <= (eps))

static std::vector<uint8_t> ramp(int w, int h) {
    std::vector<uint8_t> v(static_cast<size_t>(w) * h * 3);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            uint8_t* p = &v[(static_cast<size_t>(y) * w + x) * 3];
            p[0] = static_cast<uint8_t>(x * 255 / std::max(1, w - 1));
            p[1] = static_cast<uint8_t>(y * 255 / std::max(1, h - 1));
            p[2] = static_cast<uint8_t>((x + y) * 255 / std::max(1, w + h - 2));
        }
    return v;
}
static Editor make(int w, int h, Precision pr) {
    Editor e; auto d = ramp(w, h);
    e.loadRgb8(w, h, d.data()); e.setPrecision(pr); return e;
}
static Editor solid(uint8_t r, uint8_t g, uint8_t b, Precision pr) {
    Editor e; std::vector<uint8_t> d(4 * 4 * 3);
    for (int i = 0; i < 16; ++i) { d[i*3]=r; d[i*3+1]=g; d[i*3+2]=b; }
    e.loadRgb8(4, 4, d.data()); e.setPrecision(pr); e.setViewMode(ViewMode::Crop); e.setCrop(0,0,4,4); return e;
}

int main() {
    for (Precision pr : {Precision::Integer8, Precision::Float32}) {
        // 1. korekta neutralna
        Editor e = make(64, 48, pr); e.setViewMode(ViewMode::Crop); e.setCrop(0, 0, 64, 48);
        auto d = ramp(64, 48); auto out = e.render(); bool same = true;
        for (int i = 0; i < 64 * 48; ++i) for (int c = 0; c < 3; ++c) same &= out.rgba[i*4+c] == d[i*3+c];
        CHECK(same);

        // 2. gamma, jasność, kontrast
        { Editor s = solid(128,128,128,pr); s.mutableAdjustments().master.gamma = 2.0;
          int v = s.render().rgba[0]; CHECK(v == (int)std::floor(255*std::pow(128/255.0,2)+0.5)); } 
        { Editor s = solid(100,100,100,pr); s.mutableAdjustments().master.brightness = 30; CHECK(s.render().rgba[0] == 130); }
        { Editor s = solid(200,200,200,pr); s.mutableAdjustments().master.contrast = 0.5;
          CHECK(s.render().rgba[0] == (int)std::floor((200-127.5)*0.5+127.5+0.5)); }  
        { Editor s = solid(100,100,100,pr); s.mutableAdjustments().channel[1].brightness = 50;
          auto o = s.render(); CHECK(o.rgba[0]==100 && o.rgba[1]==150 && o.rgba[2]==100); }
        // 3. poziomy
        { Editor s = solid(50,125,200,pr); auto& m = s.mutableAdjustments().master; m.levelsLo = 50; m.levelsHi = 200;
          auto o = s.render(); CHECK(o.rgba[0]==0 && o.rgba[2]==255 && (o.rgba[1]==127 || o.rgba[1]==128)); }
        // 4. zakresy tonalne
        { Editor dark = solid(0,0,0,pr), white = solid(255,255,255,pr), mid = solid(128,128,128,pr);
          for (Editor* s : {&dark,&white,&mid}) { s->mutableAdjustments().master.brightness = 40; s->mutableAdjustments().range = TonalRange::Shadows; }
          CHECK(dark.render().rgba[0]==40); CHECK(white.render().rgba[0]==255); CHECK(mid.render().rgba[0]==128);
          Editor w2 = solid(255,255,255,pr); w2.mutableAdjustments().master.brightness = -40; w2.mutableAdjustments().range = TonalRange::Highlights;
          CHECK(w2.render().rgba[0]==215);
          Editor m2 = solid(128,128,128,pr); m2.mutableAdjustments().master.brightness = 40; m2.mutableAdjustments().range = TonalRange::Midtones;
          CHECK(m2.render().rgba[0]==168); }

        { Editor s = make(1000, 800, pr);
          s.setThumbnailMaxSize(100); s.mutableAdjustments().master.gamma = 0.7;
          s.setViewMode(ViewMode::Thumbnail); auto t = s.render();
          CHECK(t.w == 100 && t.h == 80); CHECK(s.lastProcessedPixels() == 100u*80u);
          s.setViewMode(ViewMode::Crop); s.setCrop(300, 200, 200, 150); auto c = s.render();
          CHECK(c.w == 200 && c.h == 150); CHECK(s.lastProcessedPixels() == 200u*150u);
          s.setCrop(900, 700, 500, 500); CHECK(s.crop().x == 500 && s.crop().y == 300 && s.crop().w == 500 && s.crop().h == 500);
          s.setCropPositionNormalized(1.0, 0.0); CHECK(s.crop().x == 500 && s.crop().y == 0);
          // 5. histogram
          Histogram th = s.thumbnailHistogram(); CHECK(th.pixels == 100u*80u);
          Histogram fh = s.fullHistogram(); CHECK(fh.pixels == 1000u*800u); CHECK(s.lastProcessedPixels() == 1000u*800u);
          uint64_t sum = 0; for (auto v : fh.bins[0]) sum += v; CHECK(sum == 1000u*800u); }
        // 6. histogram oryginału
        { Editor s = make(50, 40, pr); s.mutableAdjustments().master.brightness = 20;
          Histogram o = s.fullHistogram(false); auto d2 = ramp(50, 40); std::array<uint64_t,256> ref{};
          for (int i = 0; i < 50*40; ++i) ++ref[d2[i*3]]; CHECK(o.bins[0] == ref); }
    }
    // 7. uśrednianie powierzchniowe
    { Editor e; std::vector<uint8_t> d(4*4*3, 0);
      for (int y=0;y<4;++y) for (int x=0;x<4;++x) if ((x+y)%2==0) for (int c=0;c<3;++c) d[(y*4+x)*3+c]=200;
      e.loadRgb8(4,4,d.data()); e.setThumbnailMaxSize(2); e.setPrecision(Precision::Float32);
      auto o = e.render(); CHECK(o.w==2 && o.h==2); CHECK(o.rgba[0]==100);
      Editor s = solid(77,88,99,Precision::Float32); s.setThumbnailMaxSize(3); s.setViewMode(ViewMode::Thumbnail);
      auto t = s.render(); CHECK(t.rgba[0]==77 && t.rgba[1]==88 && t.rgba[2]==99); }
    // 8. Precyzja
    { auto run = [](Precision pr) {
          Editor e = make(256, 1, pr); e.setViewMode(ViewMode::Crop); e.setCrop(0,0,256,1);
          e.mutableAdjustments().master.contrast = 0.05; e.mutableAdjustments().channel[0].contrast = 20.0;
          auto o = e.render(); double maxerr = 0; auto d = ramp(256, 1);
          for (int x = 0; x < 256; ++x) maxerr = std::max(maxerr, std::fabs(double(o.rgba[x*4]) - d[x*3]));
          return maxerr; };
      double ei = run(Precision::Integer8), ef = run(Precision::Float32);
      std::printf("blad maks. (kontrast 0.05 potem 20): integer=%.0f, float=%.0f\n", ei, ef);
      CHECK(ef <= 1.0); CHECK(ei > 5.0); }
      
    { Editor e = make(64, 64, Precision::Integer8); e.setViewMode(ViewMode::Crop); e.setCrop(0,0,64,64);
      auto base = e.render();
      for (int i = 0; i < 50; ++i) { e.mutableAdjustments().master.gamma = 0.3 + i * 0.05; e.render(); }
      e.mutableAdjustments().master.gamma = 1.0; CHECK(e.render().rgba == base.rgba); }

    std::printf("%d/%d testow OK\n", checks - fails, checks);
    return fails ? 1 : 0;
}
