#include "hud_police_mark.hpp"
#include "palette_gamma.hpp"
#include <SDL.h>
#include <algorithm>
#include <array>
#include <fstream>
#include <functional>
#include <iostream>

namespace woj::mission {
namespace {
// Edge coordinates measured on the fingerprinted PC OEM loading strip. Match
// the G aperture and orb, centre slit, P stem and horizontal arm to the HUD.
constexpr std::array<float, 9> oem_x{0, 43, 100, 130, 135, 174, 188, 226, 267};
constexpr std::array<float, 5> oem_y{0, 29, 53, 83, 124};

template<size_t N>
float map_axis(float point, const std::array<float, N>& source, const std::array<float, N>& target) {
    const auto upper = std::upper_bound(source.begin() + 1, source.end() - 1, point);
    const auto i = size_t(upper - source.begin() - 1);
    const float fraction = (point - source[i]) / (source[i + 1] - source[i]);
    return target[i] + fraction * (target[i + 1] - target[i]);
}

std::vector<float> smooth_mask(const PoliceMark& mark) {
    // The five-tap binomial kernel has a one-source-pixel standard deviation.
    // It removes jitter in the keyed contour before tracing, at its own scale.
    constexpr std::array<float, 5> weight{1/16.f, 4/16.f, 6/16.f, 4/16.f, 1/16.f};
    const int stride = mark.width + 2;
    std::vector<float> horizontal(stride * mark.height);
    for (int y = 0; y < mark.height; ++y) {
        for (int x = 0; x < stride; ++x) {
            for (int k = 0; k < 5; ++k) {
                const int sx = x + k - 3;
                if (sx >= 0 && sx < mark.width)
                    horizontal[y * stride + x] += mark.coverage[y * mark.width + sx] * weight[k];
            }
        }
    }
    std::vector<float> field(stride * (mark.height + 2));
    for (int y = 0; y < mark.height + 2; ++y) {
        for (int k = 0; k < 5; ++k) {
            const int sy = y + k - 3;
            if (sy < 0 || sy >= mark.height) continue;
            for (int x = 0; x < stride; ++x)
                field[y * stride + x] += horizontal[sy * stride + x] * weight[k];
        }
    }
    return field;
}

PoliceMark read_mark(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    constexpr int width = 267, height = 124;
    constexpr std::uint64_t oem_hash = 0xa4b011ba8b81668cULL;
    std::array<unsigned char, width * height> alpha{};
    if (!in.read(reinterpret_cast<char*>(alpha.data()), alpha.size()) ||
        in.peek() != std::char_traits<char>::eof() ||
        gamma_fingerprint(alpha.data(), alpha.size()) != oem_hash) {
        std::cerr << "[hud] Unrecognised private GP1 police mark at " << path << '\n';
        return {};
    }
    PoliceMark mark{width, height, {}};
    mark.coverage.reserve(alpha.size());
    for (unsigned char value : alpha) mark.coverage.push_back(value / 255.f);
    std::cerr << "[hud] Original GP1 loading mark active (" << width << 'x' << height << ")\n";
    return mark;
}
}

float PoliceMarkFit::map_x(float source_x) const { return map_axis(source_x, oem_x, pal_x); }
float PoliceMarkFit::map_y(float source_y) const { return map_axis(source_y, oem_y, pal_y); }

float PoliceMarkFit::map_y(float source_x, float source_y) const {
    // The little arc is the only painted contour within these measured OEM
    // bounds above the G rail. Its own first visible PAL row is lower than
    // the wings' opening. Keep its keyline tangent to the rail at y=53.
    constexpr float oem_orb_top = 32;
    const float rail = oem_y[2];
    if (source_x >= oem_x[2] - 2 && source_x <= oem_x[3] &&
        source_y >= oem_orb_top - 1 && source_y <= rail) {
        const float fraction = (source_y - oem_orb_top) / (rail - oem_orb_top);
        return pal_orb_top + fraction * (pal_y[2] - pal_orb_top);
    }
    return map_y(source_y);
}

PoliceMarkFit fit_police_mark(const PoliceMark& mark, int pal_width, int pal_height,
                             const unsigned char* pal_rgba) {
    if (mark.width != 267 || mark.height != 124 || mark.coverage.size() != 267 * 124 ||
        !pal_rgba || pal_width != 64 || pal_height != 16) return {};

    struct Run { int first, end; };
    std::vector<std::vector<Run>> rows(pal_height);
    for (int y = 0; y < pal_height; ++y) {
        for (int x = 0; x < pal_width; ++x) {
            if (!pal_rgba[4 * (y * pal_width + x) + 3]) continue;
            if (rows[y].empty() || rows[y].back().end != x) rows[y].push_back({x, x + 1});
            else rows[y].back().end = x + 1;
        }
    }
    // Read the actual PAL silhouette from top to bottom. The wings first
    // separate, then the G orb appears and finally joins the horizontal bar.
    // Below the bars only the two tapered legs remain.
    int y = 0;
    auto consume = [&](size_t count) {
        const int first = y;
        while (y < pal_height && rows[y].size() == count) ++y;
        return first;
    };
    consume(0);
    const int top = consume(2), wing = consume(3), orb = consume(4);
    const int bar = consume(3), legs = consume(2), bottom = y;
    consume(0);
    if (y != pal_height || !(top < wing && wing < orb && orb < bar && bar < legs && legs < bottom))
        return {};

    int orb_left = pal_width;
    for (int row = orb; row < bar; ++row) orb_left = std::min(orb_left, rows[row][1].first);
    const auto& rim = rows[bar - 1];
    const auto& rail = rows[(bar + legs - 1) / 2];
    PoliceMarkFit fit;
    fit.pal_x = {float(rail[0].first), float(rim[0].end), float(orb_left), float(rail[0].end),
                 float(rail[1].first), float(rail[1].end), float(rail[2].first),
                 float(rim[3].first), float(rail[2].end)};
    fit.pal_y = {float(top), float(wing), float(bar), float(legs), float(bottom)};
    fit.pal_orb_top = float(orb);
    if (std::adjacent_find(fit.pal_x.begin(), fit.pal_x.end(),
                          std::greater_equal<float>{}) != fit.pal_x.end()) return {};
    fit.field = smooth_mask(mark);
    return fit;
}

PoliceMark load_police_mark(const std::filesystem::path& mission_dir) {
    constexpr char file[] = "gp1-police-mark.bin";
    // Self-contained missions can carry their own copy. Normal ./play imports
    // share .local/ui, including when the executable is in a verification tree.
    auto mark = read_mark(mission_dir / file);
    if (!mark.coverage.empty()) return mark;
    const auto cache = mission_dir.parent_path();
    if (cache.filename() == "native-mission") {
        mark = read_mark(cache.parent_path() / "ui" / file);
        if (!mark.coverage.empty()) return mark;
    }
    if (char* base = SDL_GetBasePath()) {
        const auto path = std::filesystem::u8path(base) / "../.local/ui" / file;
        SDL_free(base);
        return read_mark(path);
    }
    return {};
}
}
