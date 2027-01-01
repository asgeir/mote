// A fuzz target for reading a save or a world's file (design 0069, D4): whatever the bytes,
// reading them either refuses them, with an exception, or gives a world that loads and
// ticks. Built with libFuzzer where the compiler has it (the `fuzz` preset), and run over
// tests/fuzz/corpus by fuzz_replay.cpp everywhere else, as a test.

#include "scripting/save_file.h"

#include <mote/materials.h>
#include <mote/world.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <span>

// NOLINTNEXTLINE(readability-identifier-naming): libFuzzer's name for it.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
    static const mote::Materials materials = mote::standard_materials();
    mote::World world(materials, 1, 1, 1);
    const std::span<const std::byte> bytes(reinterpret_cast<const std::byte *>(data), size);
    mote::SaveData save;
    try {
        save = mote::decode_save(bytes, world);
    } catch (const std::exception &) {
        return 0; // refused, as a broken file should be
    }
    // Read whole: it is a world the engine can load and step.
    world.load(save.world);
    for (int i = 0; i < 3; ++i)
        world.step();
    return 0;
}
