#pragma once

// Bytes written and read field by field, little-endian, for save files (design 0046, D4):
// never a struct's memory as it is, so padding and layout don't reach the file.

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace mote::detail {

/// An enum's integer, or the integer itself.
template <typename T, bool = std::is_enum_v<T>>
struct Integer
{
    using type = T;
};
template <typename T>
struct Integer<T, true>
{
    using type = std::underlying_type_t<T>;
};

class ByteWriter
{
public:
    template <typename T>
        requires std::is_integral_v<T> || std::is_enum_v<T>
    void put(T value)
    {
        using U = std::make_unsigned_t<typename Integer<T>::type>;
        auto u = static_cast<std::uint64_t>(static_cast<U>(value));
        std::array<std::byte, sizeof(U)> le{ };
        for (std::byte &b : le) {
            b = static_cast<std::byte>(u & 0xffU);
            u >>= 8U;
        }
        m_bytes.insert(m_bytes.end(), le.begin(), le.end());
    }
    void put(bool value) { put(static_cast<std::uint8_t>(value ? 1 : 0)); }
    void put(float value) { put(std::bit_cast<std::uint32_t>(value)); }
    void put(double value) { put(std::bit_cast<std::uint64_t>(value)); }
    void put(std::string_view text)
    {
        put(static_cast<std::uint32_t>(text.size()));
        raw(std::as_bytes(std::span(text.data(), text.size())));
    }
    void raw(std::span<const std::byte> bytes)
    {
        m_bytes.insert(m_bytes.end(), bytes.begin(), bytes.end());
    }

    std::vector<std::byte> &bytes() noexcept { return m_bytes; }
    const std::vector<std::byte> &bytes() const noexcept { return m_bytes; }
    std::size_t size() const noexcept { return m_bytes.size(); }

private:
    std::vector<std::byte> m_bytes;
};

/// Thrown when the bytes run out or say something impossible.
class BadBytes : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

class ByteReader
{
public:
    explicit ByteReader(std::span<const std::byte> bytes) : m_bytes(bytes) { }

    template <typename T>
        requires std::is_integral_v<T> || std::is_enum_v<T>
    void get(T &value)
    {
        using U = std::make_unsigned_t<typename Integer<T>::type>;
        const std::span<const std::byte> b = take(sizeof(U));
        U u = 0;
        for (std::size_t i = sizeof(U); i-- > 0;) {
            if constexpr (sizeof(U) > 1)
                u = static_cast<U>(u << 8U);
            u = static_cast<U>(u | std::to_integer<U>(b[i]));
        }
        value = static_cast<T>(u);
    }
    void get(bool &value)
    {
        std::uint8_t b = 0;
        get(b);
        if (b > 1)
            throw BadBytes("a boolean that is neither 0 nor 1");
        value = b == 1;
    }
    void get(float &value)
    {
        std::uint32_t u = 0;
        get(u);
        value = std::bit_cast<float>(u);
    }
    void get(double &value)
    {
        std::uint64_t u = 0;
        get(u);
        value = std::bit_cast<double>(u);
    }
    void get(std::string &text)
    {
        std::uint32_t n = 0;
        get(n);
        const std::span<const std::byte> b = take(n);
        text.assign(reinterpret_cast<const char *>(b.data()), b.size());
    }
    /// A count of things each at least `each` bytes long, checked against what is left, so
    /// a broken count can't ask for gigabytes.
    std::size_t count(std::size_t each = 1)
    {
        std::uint32_t n = 0;
        get(n);
        if (each > 0 && n > left() / each)
            throw BadBytes("a count of " + std::to_string(n) + " past the end");
        return n;
    }
    std::span<const std::byte> take(std::size_t n)
    {
        if (n > left())
            throw BadBytes("the bytes end early");
        const std::span<const std::byte> out = m_bytes.subspan(m_at, n);
        m_at += n;
        return out;
    }
    std::size_t left() const noexcept { return m_bytes.size() - m_at; }

private:
    std::span<const std::byte> m_bytes;
    std::size_t m_at = 0;
};

/// The table of the CRC-32 of zlib and PNG, a byte at a time.
inline constexpr std::array<std::uint32_t, 256> crc32_table = [] {
    std::array<std::uint32_t, 256> table{ };
    for (std::uint32_t n = 0; n < 256; ++n) {
        std::uint32_t c = n;
        for (int k = 0; k < 8; ++k)
            c = (c >> 1U) ^ (0xedb88320U & (0U - (c & 1U)));
        table[n] = c;
    }
    return table;
}();

/// The CRC-32 of zlib and PNG, of `bytes`.
inline std::uint32_t crc32(std::span<const std::byte> bytes) noexcept
{
    std::uint32_t crc = 0xffffffffU;
    for (const std::byte b : bytes)
        crc = crc32_table[(crc ^ std::to_integer<std::uint32_t>(b)) & 0xffU] ^ (crc >> 8U);
    return ~crc;
}

} // namespace mote::detail
