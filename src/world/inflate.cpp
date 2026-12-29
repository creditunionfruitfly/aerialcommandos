#include "inflate.hpp"

#include <algorithm>
#include <array>
#include <cstring>

// Original, read-only implementation of RFC 1950 and RFC 1951 for the CPU-only,
// Windows and WebAssembly builds. No streams, dictionaries or platform DLLs.
namespace world::storage {
namespace {
using Byte = std::uint8_t;
using Bytes = std::span<const Byte>;
struct Invalid {};

struct Bits {
    Bytes source;
    std::uint32_t word = 0;
    unsigned count = 0;
    void refill(unsigned n) {
        while (count < n && !source.empty()) {
            word |= std::uint32_t(source.front()) << count;
            source = source.subspan(1);
            count += 8;
        }
    }
    unsigned take(unsigned n) {
        refill(n);
        if (count < n) throw Invalid{};
        const unsigned value = word & ((1u << n) - 1);
        word >>= n;
        count -= n;
        return value;
    }
    void align() { (void)take(count % 8); }
};

struct Tree {
    static constexpr unsigned prefix = 9, limit = 15;
    std::array<unsigned, limit + 1> first{}, offsets{}, counts{};
    std::array<std::uint16_t, 288> symbols{};
    std::array<std::uint16_t, 1 << prefix> direct{};

    explicit Tree(Bytes lengths, bool optional = false) {
        for (const auto length : lengths) {
            if (length > limit) throw Invalid{};
            if (length != 0) ++counts[length];
        }
        unsigned code = 0, used = 0;
        for (unsigned width = 1; width <= limit; ++width) {
            first[width] = code;
            offsets[width] = used;
            used += counts[width];
            code += counts[width];
            if (code > (1u << width)) throw Invalid{};
            code *= 2;
        }
        if (!used && optional) return;
        if (code < (1u << (limit + 1)) && !(used == 1 && counts[1] == 1)) throw Invalid{};
        auto next = offsets;
        for (unsigned i = 0; i < lengths.size(); ++i) {
            const unsigned width = lengths[i];
            if (width == 0) continue;
            const unsigned index = next[width]++;
            symbols[index] = std::uint16_t(i);
            if (width > prefix) continue;
            // Canonical code bits arrive most significant first in a byte
            // stream otherwise consumed least significant bit first.
            unsigned pattern = 0;
            unsigned canonical = first[width] + index - offsets[width];
            for (unsigned n = 0; n < width; ++n) {
                pattern = (pattern << 1) | (canonical & 1);
                canonical >>= 1;
            }
            for (unsigned slot = pattern; slot < direct.size(); slot += 1u << width)
                direct[slot] = std::uint16_t((i << 4) | width);
        }
    }

    unsigned read(Bits& bits) const {
        bits.refill(prefix);
        const unsigned shortcut = direct[bits.word & ((1u << prefix) - 1)];
        if (shortcut) {
            (void)bits.take(shortcut & 15);
            return shortcut >> 4;
        }
        unsigned code = 0;
        for (unsigned n = 1; n <= limit; ++n) {
            code = (code << 1) | bits.take(1);
            const unsigned index = code - first[n];
            if (index < counts[n]) return symbols[offsets[n] + index];
        }
        throw Invalid{};
    }
};

struct Decoder {
    Bits bits;
    std::span<Byte> out;
    std::size_t pos = 0;
    std::size_t window = 0;

    void stored() {
        bits.align();
        const unsigned size = bits.take(16);
        if (bits.take(16) != (size ^ 65535u) || size > out.size() - pos) throw Invalid{};
        for (unsigned i = 0; i < size; ++i) out[pos++] = Byte(bits.take(8));
    }

    void compressed(const Tree& lengths, const Tree& distances) {
        // RFC 1951 §3.2.5, length and distance base values.
        static constexpr unsigned runs[]{3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
                                         35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
        for (;;) {
            const unsigned code = lengths.read(bits);
            if (code == 256) return;
            if (code < 256) {
                if (pos >= out.size()) throw Invalid{};
                out[pos++] = Byte(code);
                continue;
            }
            if (code > 285) throw Invalid{};
            const unsigned n = code - 257;
            const unsigned count = runs[n] + bits.take(n < 8 || n == 28 ? 0 : n / 4 - 1);
            const unsigned dist = distances.read(bits);
            if (dist >= 30) throw Invalid{};
            const unsigned more = dist < 4 ? 0 : dist / 2 - 1;
            const unsigned base = dist < 4 ? dist + 1 : 1 + ((2 + (dist & 1)) << more);
            const unsigned back = base + bits.take(more);
            if (back > pos || back > window || count > out.size() - pos) throw Invalid{};
            Byte* to = out.data() + pos;
            const Byte* from = to - back;
            if (back == 1) std::memset(to, *from, count);
            else if (back >= count) std::memcpy(to, from, count);
            else for (unsigned i = 0; i < count; ++i) to[i] = from[i];
            pos += count;
        }
    }

    void dynamic() {
        const unsigned n = bits.take(5) + 257, m = bits.take(5) + 1, k = bits.take(4) + 4;
        if (n > 286 || m > 32) throw Invalid{};
        constexpr unsigned order[]{16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
        std::array<Byte, 19> codes{};
        for (unsigned i = 0; i < k; ++i) codes[order[i]] = Byte(bits.take(3));
        const Tree alphabet(codes);
        std::array<Byte, 286 + 32> values{};
        for (unsigned i = 0; i < n + m;) {
            const unsigned value = alphabet.read(bits);
            if (value < 16) {
                values[i++] = Byte(value);
                continue;
            }
            if (value == 16 && !i) throw Invalid{};
            const Byte previous = value == 16 ? values[i-1] : 0;
            const unsigned span = value == 16 ? bits.take(2) + 3 : value == 17 ? bits.take(3) + 3 : bits.take(7) + 11;
            if (span > n + m - i) throw Invalid{};
            std::fill_n(values.data() + i, span, previous);
            i += span;
        }
        if (!values[256]) throw Invalid{};
        compressed(Tree(Bytes(values).first(n)), Tree(Bytes(values).subspan(n, m), true));
    }

    void fixed() {
        static const Tree lengths = [] {
            std::array<Byte, 288> values{};
            for (unsigned i = 0; i < values.size(); ++i)
                values[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            return Tree(values);
        }();
        static const Tree distances = [] {
            std::array<Byte, 32> values{};
            values.fill(5);
            return Tree(values);
        }();
        compressed(lengths, distances);
    }

    bool run(std::uint32_t check) {
        bool last = false;
        while (!last) {
            last = bits.take(1) != 0;
            const unsigned mode = bits.take(2);
            if (mode == 0) stored();
            else if (mode == 1) fixed();
            else if (mode == 2) dynamic();
            else throw Invalid{};
        }
        bits.align();
        if (!bits.source.empty() || bits.count != 0 || pos != out.size()) return false;
        // Adler-32. Bound the interval between reductions to avoid overflow.
        std::uint32_t first = 1, second = 0;
        while (!out.empty()) {
            const auto length = std::min<std::size_t>(out.size(), 4096);
            for (const auto byte : out.first(length)) {
                first += byte;
                second += first;
            }
            first %= 65521;
            second %= 65521;
            out = out.subspan(length);
        }
        return ((second << 16) | first) == check;
    }
};
} // namespace

bool inflate(Bytes stream, std::span<std::uint8_t> output) {
    if (stream.size() < 8 || (stream[0] & 15) != 8 || stream[0] >> 4 > 7 || (stream[1] & 32) ||
        ((unsigned(stream[0]) << 8) | stream[1]) % 31 != 0) return false;
    std::uint32_t check = 0;
    for (const auto value : stream.last(4)) check = (check << 8) | value;
    try {
        Decoder decoder{{stream.subspan(2, stream.size() - 6)}, output, 0, std::size_t{1} << (8 + (stream[0] >> 4))};
        return decoder.run(check);
    } catch (const Invalid&) {
        return false;
    }
}
} // namespace world::storage
