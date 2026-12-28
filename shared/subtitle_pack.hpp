// English subtitle pack v1. Load once outside the mixer. See SUBTITLE-PACK.md.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <new>
#include <utility>
#include <vector>
#include <cerrno>
#ifdef _WIN32
#include "readonly_file.h"
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace gp_sub {

struct Cue {
    unsigned begin, end;  // First source millisecond in [start, end), first one out.
    char speaker[32], words[128];
    unsigned priority;
};
struct Take {
    char key[32];
    std::vector<Cue> cues;
};
using Pack = std::vector<Take>;

namespace detail {
constexpr unsigned max_bytes = 4u << 20;
constexpr unsigned max_takes = 2048;
constexpr unsigned max_cues = 32768;
constexpr unsigned max_per_take = 2048;

#ifndef _WIN32
struct File {
    int fd;
    ~File() { if (fd >= 0) ::close(fd); }
};
#endif

// A CRC protects the header and payload against accidental corruption.
inline std::uint32_t crc32_ieee(const unsigned char *p, std::size_t n) {
    std::uint32_t crc = 0xffffffffu;
    for (; n; --n) {
        crc ^= *p++;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
    }
    return ~crc;
}

struct Reader {
    const unsigned char *p, *end;

    // Read little-endian integers without relying on host alignment or layout.
    bool number(std::uint32_t& value, unsigned bytes = 4) {
        if (std::size_t(end - p) < bytes) return false;
        value = 0;
        for (unsigned i = 0; i < bytes; ++i)
            value |= std::uint32_t(*p++) << (i * 8);
        return true;
    }

    template<std::size_t N>
    bool text(char (&dst)[N], bool key, bool breaks) {
        std::uint32_t n;
        if (!number(n, 1) || !n || n >= N || std::size_t(end - p) < n) return false;
        if (p[0] == ' ' || p[n-1] == ' ') return false;
        for (unsigned i = 0; i < n; ++i) {
            const unsigned char c = p[i];
            if (c < 32 || c > 126) return false;
            if (key && !(('a' <= c && c <= 'z') || ('A' <= c && c <= 'Z') ||
                         ('0' <= c && c <= '9') || c == '-' || c == '_')) return false;
            if (c == '|') {
                if (!breaks || !i || i+1 == n || p[i-1] == ' ' || p[i+1] == ' ') return false;
                breaks = false;
            }
        }
        std::memcpy(dst, p, n);
        dst[n] = 0;
        p += n;
        return true;
    }
};

// The adapter reports floor milliseconds. The first eligible tick is ceil(frame/rate).
inline std::uint64_t tick(std::uint32_t frame, std::uint32_t rate) {
    return (std::uint64_t(frame) * 1000 + rate - 1) / rate;
}

inline bool parse(const std::vector<unsigned char>& bytes, unsigned game, Pack& out) {
    if (bytes.size() < 20 || bytes.size() > max_bytes) return false;
    const auto *data = bytes.data();
    if (std::memcmp(data, "GPSB", 4) || data[4] != 1 || data[5] != game ||
        data[6] != 'e' || data[7] != 'n') return false;
    Reader trailer{data + bytes.size() - 4, data + bytes.size()};
    std::uint32_t crc;
    if (!trailer.number(crc) || crc != crc32_ieee(data, bytes.size()-4)) return false;
    Reader in{data + 8, data + bytes.size() - 4};
    std::uint32_t total, size;
    if (!in.number(size) || size != bytes.size() || !in.number(total) ||
        !total || total > max_takes) return false;
    Pack result;
    result.reserve(total);
    unsigned remaining = max_cues;
    for (unsigned i = 0; i < total; ++i) {
        Take t{};
        std::uint32_t rate, frames, count;
        if (!in.text(t.key, true, false) ||
            (i && std::strcmp(result.back().key, t.key) >= 0) ||
            !in.number(rate) || rate < 8000 || rate > 192000 ||
            !in.number(frames) || !frames || tick(frames, rate) >= (1u << 24) ||
            !in.number(count, 2) || !count || count > max_per_take || count > remaining ||
            in.end - in.p < 32 || std::all_of(in.p, in.p+32, [](unsigned char x){ return !x; }))
            return false;
        in.p += 32;  // Source digest, retained for offline provenance.
        remaining -= count;
        t.cues.reserve(count);
        std::uint32_t last = 0;
        for (unsigned j = 0; j < count; ++j) {
            Cue c{};
            std::uint32_t begin, end, priority;
            if (!in.number(begin) || !in.number(end) || begin < last ||
                begin >= end || end > frames || !in.number(priority, 1) || priority > 3 ||
                !in.text(c.speaker, false, false) || !in.text(c.words, false, true))
                return false;
            last = end;
            c.begin = static_cast<unsigned>(tick(begin, rate));
            c.end = static_cast<unsigned>(tick(end, rate));
            if (c.begin >= c.end) return false;
            c.priority = priority;
            t.cues.push_back(c);
        }
        result.push_back(std::move(t));
    }
    if (in.p != in.end) return false;
    out.swap(result);
    return true;
}
} // namespace detail

// Always leave the caller's pack unchanged if the optional file fails to load.
inline bool load(const char *absolute_path, const char *game, Pack& out) noexcept {
    if (!absolute_path || !game) return false;
    const unsigned which = !std::strcmp(game,"gp1") ? 1 : !std::strcmp(game,"gp2") ? 2 : 0;
    if (!which) return false;
#ifdef _WIN32
    try {
        if (!std::filesystem::u8path(absolute_path).is_absolute()) return false;
        gp_readonly_file raw{};
        if (!gp_readonly_open_bounded(&raw,absolute_path,detail::max_bytes)) return false;
        struct Close { gp_readonly_file& file; ~Close() { gp_readonly_close(&file); } } close{raw};
        if (raw.size < 20) return false;
        std::vector<unsigned char> bytes(raw.data,raw.data+raw.size);
        return detail::parse(bytes,which,out);
    } catch (const std::exception&) {
        return false;
    }
#else
    if (absolute_path[0] != '/') return false;
    detail::File file{::open(absolute_path, O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOCTTY)};
    struct stat meta{};
    if (file.fd < 0 || ::fstat(file.fd, &meta) || !S_ISREG(meta.st_mode) ||
        meta.st_size < 20 || std::uint64_t(meta.st_size) > detail::max_bytes) return false;
    try {
        std::vector<unsigned char> bytes(static_cast<std::size_t>(meta.st_size));
        std::size_t done = 0;
        while (done < bytes.size()) {
            const auto n = ::read(file.fd, bytes.data()+done, bytes.size()-done);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) return false;
            done += static_cast<std::size_t>(n);
        }
        unsigned char extra;
        return ::read(file.fd, &extra, 1) == 0 && detail::parse(bytes, which, out);
    } catch (const std::bad_alloc&) {
        return false;
    }

#endif
}
} // namespace gp_sub
