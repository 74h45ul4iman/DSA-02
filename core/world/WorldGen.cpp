// WorldGen.cpp - see WorldGen.h. Read top to bottom: noise -> elevation -> biome -> resources.
#include "core/world/WorldGen.h"

#if defined(_MSC_VER)
#pragma warning(push, 0)              // third-party header: do not let /W4 judge it
#endif
#include "FastNoiseLite/FastNoiseLite.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace tge {
namespace worldgen {

namespace {

int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// FBm OpenSimplex2 noise in [0, 1].
float noise01(FastNoiseLite& n, int x, int y) {
    return (n.GetNoise((float)x, (float)y) + 1.0f) * 0.5f;
}

Terrain biome(int e, int moisture, int temperature) {
    if (e < SEA_DEEP) return Terrain::DeepOcean;
    if (e < SEA) return Terrain::Ocean;
    if (e < SHORE) return Terrain::Beach;
    if (e >= SNOWLINE || (e >= PEAK && temperature < 30)) return Terrain::Snow;
    if (e >= PEAK) return Terrain::Mountain;
    if (e >= HILLS) return Terrain::Hills;
    if (moisture >= 80 && e < 58) return Terrain::Lake;           // wet lowland basin
    if (moisture < 30 && temperature >= 50) return Terrain::Desert;
    if (moisture >= 56) return Terrain::Forest;
    return Terrain::Grass;
}

} // namespace

char terrainChar(Terrain t) {
    switch (t) {
        case Terrain::DeepOcean: return '~';
        case Terrain::Ocean: return '-';
        case Terrain::Lake: return 'o';
        case Terrain::Beach: return '.';
        case Terrain::Grass: return ',';
        case Terrain::Forest: return 'T';
        case Terrain::Desert: return ':';
        case Terrain::Hills: return 'n';
        case Terrain::Mountain: return 'A';
        case Terrain::Snow: return '*';
    }
    return '?';
}

int foodCap(const Tile& t) {
    switch (t.terrain) {
        case Terrain::Grass:  return 2 + t.fertility / 20;   // 2..7
        case Terrain::Forest: return 3 + t.fertility / 16;   // 3..9
        case Terrain::Hills:  return 1;
        default:              return 0;
    }
}

void generate(World& w, int32_t elevationSeed, int32_t moistureSeed) {
    FastNoiseLite elev(elevationSeed);
    elev.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
    elev.SetFractalType(FastNoiseLite::FractalType_FBm);
    elev.SetFractalOctaves(4);
    elev.SetFrequency(0.045f);

    FastNoiseLite moist(moistureSeed);
    moist.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
    moist.SetFractalType(FastNoiseLite::FractalType_FBm);
    moist.SetFractalOctaves(3);
    moist.SetFrequency(0.06f);

    const int W = w.width(), H = w.height();
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            // Island shaping ("square bump"): d = 0 in the centre, 1 at the map edge.
            const float nx = 2.0f * (float)x / (float)(W - 1) - 1.0f;
            const float ny = 2.0f * (float)y / (float)(H - 1) - 1.0f;
            const float d = 1.0f - (1.0f - nx * nx) * (1.0f - ny * ny);
            float e = 0.5f * noise01(elev, x, y) + 0.5f * (1.0f - d);   // mix noise with the island mask
            e = e * e * 1.30f;                                          // redistribution: flatter lowlands
            const float m = noise01(moist, x, y);

            Tile t;
            t.elevation = (uint8_t)clampInt((int)(e * 100.0f), 0, 100);
            t.moisture = (uint8_t)clampInt((int)(m * 100.0f), 0, 100);
            // Temperature: warm south, cool north; height cools.
            const int latitude = 85 - (H - 1 - y) * 40 / (H - 1);      // 45 (north) .. 85 (south)
            t.temperature = (uint8_t)clampInt(latitude - (t.elevation > SHORE ? (t.elevation - SHORE) : 0), 0, 100);
            if (x == 0 || y == 0 || x == W - 1 || y == H - 1) t.elevation = 0;   // the rim is always deep sea
            t.terrain = biome(t.elevation, t.moisture, t.temperature);

            // Fertility and vegetation follow water and terrain (integers from here on).
            switch (t.terrain) {
                case Terrain::Grass:  t.fertility = (uint8_t)clampInt(35 + t.moisture / 2, 0, 100);
                                      t.vegetation = (uint8_t)clampInt(25 + t.moisture / 3, 0, 100); break;
                case Terrain::Forest: t.fertility = (uint8_t)clampInt(45 + t.moisture / 2, 0, 100);
                                      t.vegetation = (uint8_t)clampInt(55 + t.moisture / 2, 0, 100); break;
                case Terrain::Hills:  t.fertility = 20; t.vegetation = 20; break;
                case Terrain::Desert: t.fertility = 5;  t.vegetation = 5;  break;
                case Terrain::Beach:  t.fertility = 10; t.vegetation = 5;  break;
                default:              t.fertility = 0;  t.vegetation = 0;  break;
            }

            // Starting resources: food is scarce on purpose (half of the tile's cap, rounded down).
            t.stock[(int)Resource::Food]  = (uint16_t)(foodCap(t) / 2);
            const bool water = t.terrain == Terrain::Lake || t.terrain == Terrain::Ocean ||
                               t.terrain == Terrain::DeepOcean;
            t.stock[(int)Resource::Water] = (uint16_t)(water ? 500 : 0);
            t.stock[(int)Resource::Wood]  = (uint16_t)(t.terrain == Terrain::Forest ? 20 + t.vegetation : 0);
            t.stock[(int)Resource::Stone] = (uint16_t)(t.terrain == Terrain::Hills ? 60
                                          : (t.terrain == Terrain::Mountain ? 120 : 0));
            w.tileMut({(int16_t)x, (int16_t)y}) = t;
        }
    }
}

std::string ascii(const World& w) {
    std::string s;
    s.reserve((size_t)(w.width() + 1) * (size_t)w.height());
    for (int y = 0; y < w.height(); ++y) {
        for (int x = 0; x < w.width(); ++x) s += terrainChar(w.tile({(int16_t)x, (int16_t)y}).terrain);
        s += '\n';
    }
    return s;
}

} // namespace worldgen
} // namespace tge
