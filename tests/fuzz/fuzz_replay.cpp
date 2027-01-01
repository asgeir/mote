// Runs the fuzz target over each file of the folders given (design 0069, D4), as libFuzzer
// would run one input: so the corpus, and each file a fuzz run found, stays a test on every
// platform, with or without libFuzzer. A fuzz build reads on past a CRC that doesn't match,
// and a file it found has such CRCs: each is mended first, so the same bytes reach the
// same checks here.

#include "base/bytes.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <span>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size);

namespace {

std::uint32_t read_u32(const std::vector<char> &b, std::size_t at)
{
    std::uint32_t v = 0;
    for (std::size_t i = 4; i-- > 0;)
        v = (v << 8U) | static_cast<std::uint8_t>(b[at + i]);
    return v;
}

/// Each section's CRC made right for its bytes, as far as the file's lengths allow:
/// `MOTESAVE`, the format, the engine's version, then sections of a tag, a byte, a length,
/// the CRC and the bytes.
void mend_crcs(std::vector<char> &b)
{
    std::size_t at = 8 + 4;
    if (b.size() < at + 4)
        return;
    at += 4 + std::size_t{ read_u32(b, at) };
    while (at + 13 <= b.size()) {
        const std::size_t length = read_u32(b, at + 5);
        const std::size_t start = at + 13;
        if (length > b.size() - start)
            return;
        const std::uint32_t crc = mote::detail::crc32(std::span<const std::byte>(
                reinterpret_cast<const std::byte *>(b.data() + start), length));
        for (std::size_t i = 0; i < 4; ++i)
            b[at + 9 + i] = static_cast<char>((crc >> (8U * i)) & 0xffU);
        at = start + length;
    }
}

} // namespace

// NOLINTNEXTLINE(misc-const-correctness): main's own signature.
int main(int argc, char **argv)
{
    int files = 0;
    for (int i = 1; i < argc; ++i) {
        for (const auto &entry : std::filesystem::directory_iterator(argv[i])) {
            if (!entry.is_regular_file())
                continue;
            std::ifstream in(entry.path(), std::ios::binary);
            std::vector<char> bytes((std::istreambuf_iterator<char>(in)),
                                    std::istreambuf_iterator<char>());
            mend_crcs(bytes);
            LLVMFuzzerTestOneInput(reinterpret_cast<const std::uint8_t *>(bytes.data()),
                                   bytes.size());
            ++files;
        }
    }
    std::cout << files << " files read\n";
    return files > 0 ? 0 : 1;
}
