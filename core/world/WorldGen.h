// WorldGen.h - one-time island generation + an ASCII preview for picking seeds.
// Purpose: turn two noise seeds into a 64x64 island: elevation (FBm noise minus a radial falloff),
//          moisture (second noise), temperature (latitude minus height), a biome table, then
//          fertility, vegetation and starting resources. Food is deliberately SCARCE: each food tile
//          starts with a few units and regrows slowly (core/world/Ecology.h), so hunger has a cause.
// Determinism: floats are used ONLY here, during generation, and every result is stored as an
//          integer (uint8_t/uint16_t) before the simulation starts. The two noise seeds come from the
//          world RNG stream. Same seed + same compiler => identical tiles (tested).
// Complexity: generate O(W*H*octaves); ascii O(W*H).
// Who uses it: World::generate; p3run --map; tests.
// Idea from: Red Blob Games, "Making maps with noise functions" (elevation + moisture -> biome,
//          island shaping by distance, redistribution). Our own code, no copied JS.
#pragma once
#include <cstdint>
#include <string>
#include "core/world/World.h"

namespace tge {
namespace worldgen {

// Biome thresholds on the 0..100 scales. Plain constants so the report can quote them.
constexpr int SEA_DEEP   = 30;   // elevation below this: deep ocean (impassable)
constexpr int SEA        = 38;   // below this: shallow ocean (passable, slow, drinkable)
constexpr int SHORE      = 42;   // below this: beach
constexpr int HILLS      = 70;   // at or above: hills
constexpr int PEAK       = 82;   // at or above: mountain
constexpr int SNOWLINE   = 92;   // at or above: snow (or a cold mountain)

// Fills every tile of `w`. Uses two seeds derived from the world RNG by World::generate.
void generate(World& w, int32_t elevationSeed, int32_t moistureSeed);

// One character per tile, one line per row: '~' deep ocean, '-' ocean, 'o' lake, '.' beach,
// ',' grass, 'T' forest, ':' desert, 'n' hills, 'A' mountain, '*' snow.
std::string ascii(const World& w);
char terrainChar(Terrain t);

// Food that this tile can hold at most (regrowth stops here). 0 = this tile never grows food.
int foodCap(const Tile& t);

} // namespace worldgen
} // namespace tge
