#pragma once

// The names a save's ids stand for, and the map from them to this run's (design 0046, D5).

#include <mote/materials.h>

#include <cstdint>
#include <string>
#include <vector>

namespace mote::detail {

class ByteWriter;
class ByteReader;

/// Names by id: materials and particles from 0, coatings from 1.
struct Palette
{
    std::vector<std::string> materials;
    std::vector<std::string> particles;
    std::vector<std::string> coatings;
};

/// A save's ids mapped to this run's, by name.
struct Remap
{
    std::vector<MaterialId> materials;
    std::vector<ParticleId> particles;
    std::vector<std::uint8_t> coatings; ///< By the save's coating id; [0] is 0.
};

Palette palette_of(const Materials &materials);
void write_palette(ByteWriter &out, const Palette &palette);
Palette read_palette(ByteReader &in);
/// Throws std::invalid_argument naming the first name `materials` lacks.
Remap remap(const Palette &saved, const Materials &materials);

} // namespace mote::detail
