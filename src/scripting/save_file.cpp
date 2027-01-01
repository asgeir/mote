#include "scripting/save_file.h"

#include "base/bytes.h"
#include "world/saved_file.h"
#include "world/world_access.h"

#include <mote/version.h>

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <system_error>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace mote {

namespace {

constexpr std::string_view magic = "MOTESAVE";

using Tag = std::array<char, 4>;
constexpr Tag info_tag{ 'I', 'N', 'F', 'O' };
constexpr Tag palette_tag{ 'M', 'A', 'T', 'S' };
constexpr Tag keep_tag{ 'K', 'E', 'E', 'P' };
constexpr Tag world_tag{ 'W', 'R', 'L', 'D' };
constexpr Tag saved_tag{ 'S', 'A', 'V', 'D' };
constexpr Tag data_tag{ 'D', 'A', 'T', 'A' };
/// The id the next body gets (design 0068, D3): after WRLD, in format 1, so a file without
/// it, written before, is still read.
constexpr Tag next_tag{ 'N', 'E', 'X', 'T' };
/// The definitions of what is in flight (design 0075, D3): last, in format 1, and only
/// when there are any, so a file without it, written before, is still read.
constexpr Tag effects_tag{ 'E', 'F', 'C', 'T' };

std::string tag_text(const Tag &tag)
{
    return { tag.begin(), tag.end() };
}

void section(detail::ByteWriter &out, const Tag &tag, const detail::ByteWriter &payload)
{
    for (const char c : tag)
        out.put(static_cast<std::uint8_t>(c));
    out.put(std::uint8_t{ 0 }); // stored as it is: no compression yet (D4)
    const std::vector<std::byte> &bytes = payload.bytes();
    out.put(static_cast<std::uint32_t>(bytes.size()));
    out.put(detail::crc32(bytes));
    out.raw(bytes);
}

void next_section(detail::ByteWriter &out, std::uint32_t next_body)
{
    detail::ByteWriter next;
    next.put(next_body);
    section(out, next_tag, next);
}

void effects_section(detail::ByteWriter &out, const std::map<std::string, EffectDef> &effects)
{
    if (effects.empty())
        return;
    detail::ByteWriter e;
    WorldAccess::write_effects(e, effects);
    section(out, effects_tag, e);
}

struct Section
{
    Tag tag{ };
    std::span<const std::byte> payload;
};

void header(detail::ByteReader &in)
{
    const std::span<const std::byte> m = in.take(magic.size());
    if (!std::equal(magic.begin(), magic.end(), m.begin(),
                    [](char c, std::byte b) { return std::byte(c) == b; })) {
        throw std::runtime_error("not a Mote save");
    }
    std::uint32_t format = 0;
    in.get(format);
    std::string engine;
    in.get(engine);
    if (format != save_format) {
        throw std::runtime_error("a save of format " + std::to_string(format) + ", by Mote "
                                 + engine + "; this is Mote " + std::string(version())
                                 + ", which reads format " + std::to_string(save_format));
    }
}

Section next_section(detail::ByteReader &in)
{
    Section s;
    for (char &c : s.tag) {
        std::uint8_t b = 0;
        in.get(b);
        c = static_cast<char>(b);
    }
    std::uint8_t compression = 0;
    in.get(compression);
    std::uint32_t length = 0;
    in.get(length);
    std::uint32_t crc = 0;
    in.get(crc);
    s.payload = in.take(length);
    if (compression != 0) {
        throw std::runtime_error("section " + tag_text(s.tag)
                                 + " is compressed, which this Mote can't read");
    }
#ifndef FUZZING_BUILD_MODE_UNSAFE_FOR_PRODUCTION
    // A fuzz build (the fuzz preset, design 0069) reads on past a CRC that doesn't match,
    // so that its changed bytes reach the checks behind it.
    if (detail::crc32(s.payload) != crc) {
        throw std::runtime_error("section " + tag_text(s.tag)
                                 + " is damaged: its CRC doesn't match");
    }
#endif
    return s;
}

std::string os_error(const std::string &what, const std::filesystem::path &file)
{
    return what + " " + file.string() + ": " + std::generic_category().message(errno);
}

} // namespace

namespace {

/// The header, then the info: how every file of design 0046's format starts.
detail::ByteWriter start_file(std::span<const std::byte> info_bytes)
{
    detail::ByteWriter out;
    for (const char c : magic)
        out.put(static_cast<std::uint8_t>(c));
    out.put(save_format);
    out.put(version());
    detail::ByteWriter info;
    if (info_bytes.empty()) {
        info.put(std::uint8_t{ 0 }); // nil
    } else {
        info.raw(info_bytes);
    }
    section(out, info_tag, info);
    return out;
}

/// Turns what reading throws into one std::runtime_error, saying what is wrong.
template <typename F>
auto reading(const char *what, F &&f) -> decltype(f())
{
    try {
        return std::forward<F>(f)();
    } catch (const detail::BadBytes &e) {
        throw std::runtime_error(std::string("the ") + what + " is broken: " + e.what());
    } catch (const std::invalid_argument &e) {
        throw std::runtime_error(e.what());
    }
}

} // namespace

std::vector<std::byte> encode_save(const SaveData &save, const Materials &materials)
{
    detail::ByteWriter out = start_file(save.info);

    detail::ByteWriter palette;
    detail::write_palette(palette, detail::palette_of(materials));
    section(out, palette_tag, palette);

    detail::ByteWriter keep;
    keep.raw(save.keep);
    section(out, keep_tag, keep);

    detail::ByteWriter world;
    world.put(save.seed);
    world.put(save.tick);
    WorldAccess::write_saved(world, save.world);
    section(out, world_tag, world);
    next_section(out, save.next_body);

    for (const auto &[name, saved] : save.worlds) {
        detail::ByteWriter s;
        s.put(std::string_view(name));
        WorldAccess::write_saved(s, saved);
        section(out, saved_tag, s);
    }
    effects_section(out, save.effects);
    return std::move(out.bytes());
}

std::vector<std::byte> encode_world(std::span<const std::byte> info, std::uint64_t seed,
                                    std::uint64_t tick, std::uint32_t next_body,
                                    const World::Saved &world, const Materials &materials,
                                    const std::map<std::string, EffectDef> &effects)
{
    detail::ByteWriter out = start_file(info);
    detail::ByteWriter palette;
    detail::write_palette(palette, detail::palette_of(materials));
    section(out, palette_tag, palette);
    detail::ByteWriter w;
    w.put(seed);
    w.put(tick);
    WorldAccess::write_saved(w, world);
    section(out, world_tag, w);
    next_section(out, next_body);
    effects_section(out, effects);
    return std::move(out.bytes());
}

std::vector<std::byte> encode_data(std::span<const std::byte> info, std::span<const std::byte> data)
{
    detail::ByteWriter out = start_file(info);
    detail::ByteWriter d;
    d.raw(data);
    section(out, data_tag, d);
    return std::move(out.bytes());
}

std::vector<std::byte> decode_data(std::span<const std::byte> bytes)
{
    return reading("file", [&] {
        detail::ByteReader in(bytes);
        header(in);
        std::optional<std::vector<std::byte>> data;
        while (in.left() > 0) {
            const Section s = next_section(in);
            if (s.tag == data_tag) {
                data.emplace(s.payload.begin(), s.payload.end());
            } else if (s.tag != info_tag) {
                throw std::runtime_error("a section " + tag_text(s.tag)
                                         + " a data file doesn't have");
            }
        }
        if (!data)
            throw std::runtime_error("the file has no data");
        return std::move(*data);
    });
}

namespace {

/// A section of a save that comes after the palette: the world, the next body's id
/// (design 0068) or a saved world.
void read_world_section(const Tag &tag, detail::ByteReader &body, const detail::Remap &remap,
                        const World &world, SaveData &save, bool &has_world)
{
    if (tag == world_tag) {
        body.get(save.seed);
        body.get(save.tick);
        save.world = WorldAccess::read_saved(body, remap, world);
        has_world = true;
    } else if (tag == next_tag) {
        if (!has_world)
            throw std::runtime_error("section NEXT comes before the world");
        body.get(save.next_body);
    } else if (tag == saved_tag) {
        std::string name;
        body.get(name);
        save.worlds.insert_or_assign(std::move(name), WorldAccess::read_saved(body, remap, world));
    } else if (tag == effects_tag) {
        if (!has_world)
            throw std::runtime_error("section EFCT comes before the world");
        save.effects = WorldAccess::read_effects(body, remap);
    } else {
        throw std::runtime_error("a section " + tag_text(tag) + " this Mote doesn't know");
    }
}

} // namespace

SaveData decode_save(std::span<const std::byte> bytes, const World &world)
{
    return reading("save", [&] {
        detail::ByteReader in(bytes);
        header(in);
        SaveData save;
        std::optional<detail::Remap> remap;
        bool has_world = false;
        while (in.left() > 0) {
            const Section s = next_section(in);
            detail::ByteReader body(s.payload);
            if (s.tag == info_tag) {
                save.info.assign(s.payload.begin(), s.payload.end());
                continue;
            }
            if (s.tag == keep_tag) {
                save.keep.assign(s.payload.begin(), s.payload.end());
                continue;
            }
            if (s.tag == palette_tag) {
                remap = detail::remap(detail::read_palette(body), world.materials());
                continue;
            }
            if (!remap) {
                throw std::runtime_error("section " + tag_text(s.tag)
                                         + " comes before the palette");
            }
            read_world_section(s.tag, body, *remap, world, save, has_world);
            if (body.left() != 0)
                throw std::runtime_error("section " + tag_text(s.tag) + " has bytes left over");
        }
        if (!has_world)
            throw std::runtime_error("the save has no world");
        return save;
    });
}

std::vector<std::byte> read_save_info(const std::filesystem::path &file)
{
    std::ifstream stream(file, std::ios::binary);
    if (!stream)
        throw std::runtime_error(os_error("can't open", file));
    // The header and the info come first: read a little, and more if the info is long.
    std::error_code size_error;
    const std::uintmax_t size = std::filesystem::file_size(file, size_error);
    if (size_error)
        throw std::runtime_error("can't read " + file.string() + ": " + size_error.message());
    std::vector<std::byte> start(4096);
    stream.read(reinterpret_cast<char *>(start.data()), static_cast<std::streamsize>(start.size()));
    start.resize(static_cast<std::size_t>(stream.gcount()));
    try {
        detail::ByteReader in(start);
        header(in);
        const std::size_t before = start.size() - in.left();
        detail::ByteReader peek{ std::span(start).subspan(before) };
        peek.take(5); // the tag and the compression byte
        std::uint32_t length = 0;
        peek.get(length);
        // The header, the section's 13 bytes before its payload, and the payload: checked
        // against the file's size before any of it is read.
        const std::size_t whole = before + 13 + length;
        if (whole > size)
            throw detail::BadBytes("the bytes end early");
        if (whole > start.size()) {
            const std::size_t had = start.size();
            start.resize(whole);
            stream.read(reinterpret_cast<char *>(start.data() + had),
                        static_cast<std::streamsize>(whole - had));
            if (static_cast<std::size_t>(stream.gcount()) != whole - had)
                throw detail::BadBytes("the bytes end early");
        }
        detail::ByteReader again{ std::span(start).subspan(before) };
        const Section s = next_section(again);
        if (s.tag != info_tag)
            throw std::runtime_error("the save doesn't start with its info");
        return { s.payload.begin(), s.payload.end() };
    } catch (const detail::BadBytes &e) {
        throw std::runtime_error(std::string("the save is broken: ") + e.what());
    }
}

void write_atomically(const std::filesystem::path &file, std::span<const std::byte> bytes)
{
    std::filesystem::path temporary = file;
    temporary += ".tmp";
    const int fd = ::open(temporary.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0)
        throw std::runtime_error(os_error("can't write", temporary));
    const auto fail = [&](const std::string &what) {
        const std::string message = os_error(what, temporary);
        ::close(fd);
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw std::runtime_error(message);
    };
    std::size_t done = 0;
    while (done < bytes.size()) {
        const ssize_t n = ::write(fd, bytes.data() + done, bytes.size() - done);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            fail("can't write");
        done += static_cast<std::size_t>(n);
    }
    if (::fsync(fd) != 0)
        fail("can't sync");
    if (::close(fd) != 0) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw std::runtime_error(os_error("can't close", temporary));
    }
    if (std::rename(temporary.c_str(), file.c_str()) != 0) {
        const std::string message = os_error("can't rename to", file);
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw std::runtime_error(message);
    }
    // The rename itself, in the folder, so it survives a crash too.
    const int dir = ::open(file.parent_path().empty() ? "." : file.parent_path().c_str(),
                           O_RDONLY | O_CLOEXEC);
    if (dir >= 0) {
        (void)::fsync(dir);
        ::close(dir);
    }
}

std::vector<std::byte> read_whole(const std::filesystem::path &file)
{
    std::ifstream stream(file, std::ios::binary | std::ios::ate);
    if (!stream)
        throw std::runtime_error(os_error("can't open", file));
    const std::streamsize size = stream.tellg();
    stream.seekg(0);
    std::vector<std::byte> bytes(static_cast<std::size_t>(size));
    if (!stream.read(reinterpret_cast<char *>(bytes.data()), size))
        throw std::runtime_error(os_error("can't read", file));
    return bytes;
}

bool saves_path(std::string_view name) noexcept
{
    int parts = 0;
    for (;;) {
        const std::size_t slash = name.find('/');
        if (!save_name(name.substr(0, slash)) || ++parts > 4)
            return false;
        if (slash == std::string_view::npos)
            return true;
        name.remove_prefix(slash + 1);
    }
}

std::optional<WorldFileName> world_file_name(std::string_view name) noexcept
{
    const std::size_t dot = name.rfind('.');
    if (dot == std::string_view::npos || dot + 1 == name.size())
        return std::nullopt;
    const std::string_view digits = name.substr(dot + 1);
    if (digits.size() > 9
        || !std::ranges::all_of(digits, [](char c) { return c >= '0' && c <= '9'; }))
        return std::nullopt;
    const std::string_view base = name.substr(0, dot);
    if (!saves_path(base))
        return std::nullopt;
    std::uint32_t n = 0;
    for (const char c : digits)
        n = n * 10 + static_cast<std::uint32_t>(c - '0');
    if (n == 0)
        return std::nullopt;
    return WorldFileName{ std::string(base), n };
}

bool save_name(std::string_view name) noexcept
{
    return !name.empty() && name.size() <= 64 && name.front() != ' ' && name.back() != ' '
            && std::ranges::all_of(name, [](char c) {
                   return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                           || c == ' ' || c == '-' || c == '_';
               });
}

} // namespace mote
