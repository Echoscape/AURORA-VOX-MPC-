// Inflate.h - small zlib/DEFLATE decoder (RFC 1950/1951), used to read the compressed note
// tables inside Waves .xps presets. Load time only, not realtime. No dependencies.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace av::inflate
{
struct Bits
{
    const uint8_t* p; size_t n, pos = 0; uint32_t buf = 0; int cnt = 0; bool bad = false;
    Bits (const uint8_t* d, size_t len) : p (d), n (len) {}
    int bit()
    {
        if (cnt == 0) { if (pos >= n) { bad = true; return 0; } buf = p[pos++]; cnt = 8; }
        const int b = buf & 1; buf >>= 1; --cnt; return b;
    }
    uint32_t bits (int k) { uint32_t v = 0; for (int i = 0; i < k; ++i) v |= (uint32_t) bit() << i; return v; }
    void align() { cnt = 0; }
};

struct Huff
{
    uint16_t count[16] = {}, sym[320] = {};
    void build (const uint8_t* len, int n)
    {
        for (auto& c : count) c = 0;
        for (int i = 0; i < n; ++i) count[len[i]]++;
        count[0] = 0;
        uint16_t offs[16]; offs[1] = 0;
        for (int i = 1; i < 15; ++i) offs[i + 1] = offs[i] + count[i];
        for (int i = 0; i < n; ++i) if (len[i]) sym[offs[len[i]]++] = (uint16_t) i;
    }
    int decode (Bits& b) const
    {
        int code = 0, first = 0, index = 0;
        for (int l = 1; l < 16; ++l)
        {
            code |= b.bit();
            const int c = count[l];
            if (code - c < first) return sym[index + (code - first)];
            index += c; first += c; first <<= 1; code <<= 1;
            if (b.bad) return -1;
        }
        return -1;
    }
};

inline bool block (Bits& b, const Huff& lit, const Huff& dist, std::vector<uint8_t>& out)
{
    static const uint16_t lbase[] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
    static const uint8_t lext[] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    static const uint16_t dbase[] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
    static const uint8_t dext[] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
    while (true)
    {
        const int s = lit.decode (b);
        if (s < 0 || b.bad) return false;
        if (s < 256) { out.push_back ((uint8_t) s); continue; }
        if (s == 256) return true;
        const int li = s - 257;
        if (li >= 29) return false;
        const int len = lbase[li] + (int) b.bits (lext[li]);
        const int ds = dist.decode (b);
        if (ds < 0 || ds >= 30) return false;
        const size_t d = dbase[ds] + b.bits (dext[ds]);
        if (d > out.size()) return false;
        for (int i = 0; i < len; ++i) out.push_back (out[out.size() - d]);
        if (out.size() > (64u << 20)) return false;
    }
}

// zlib stream (2-byte header) or raw deflate
inline bool zlib (const uint8_t* data, size_t n, std::vector<uint8_t>& out)
{
    size_t start = 0;
    if (n >= 2 && (data[0] & 0x0f) == 8 && ((data[0] << 8) | data[1]) % 31 == 0) start = 2;
    Bits b (data + start, n - start);
    int final = 0;
    while (! final)
    {
        final = b.bit();
        const int type = (int) b.bits (2);
        if (b.bad) return false;
        if (type == 0)
        {
            b.align();
            if (b.pos + 4 > b.n) return false;
            const int len = b.p[b.pos] | (b.p[b.pos + 1] << 8);
            b.pos += 4;
            if (b.pos + len > b.n) return false;
            out.insert (out.end(), b.p + b.pos, b.p + b.pos + len);
            b.pos += len;
        }
        else if (type == 1)
        {
            uint8_t l[320];
            int i = 0;
            for (; i < 144; ++i) l[i] = 8;
            for (; i < 256; ++i) l[i] = 9;
            for (; i < 280; ++i) l[i] = 7;
            for (; i < 288; ++i) l[i] = 8;
            Huff lit, dist; lit.build (l, 288);
            uint8_t dl[30]; for (auto& x : dl) x = 5;
            dist.build (dl, 30);
            if (! block (b, lit, dist, out)) return false;
        }
        else if (type == 2)
        {
            const int hlit = (int) b.bits (5) + 257, hdist = (int) b.bits (5) + 1, hclen = (int) b.bits (4) + 4;
            static const uint8_t order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
            uint8_t cl[19] = {};
            for (int i = 0; i < hclen; ++i) cl[order[i]] = (uint8_t) b.bits (3);
            Huff clh; clh.build (cl, 19);
            uint8_t lens[320] = {};
            int i = 0;
            while (i < hlit + hdist)
            {
                const int s = clh.decode (b);
                if (s < 0 || b.bad) return false;
                if (s < 16) lens[i++] = (uint8_t) s;
                else
                {
                    int rep = 0; uint8_t v = 0;
                    if (s == 16) { if (i == 0) return false; v = lens[i - 1]; rep = 3 + (int) b.bits (2); }
                    else if (s == 17) rep = 3 + (int) b.bits (3);
                    else rep = 11 + (int) b.bits (7);
                    while (rep-- && i < hlit + hdist) lens[i++] = v;
                }
            }
            Huff lit, dist; lit.build (lens, hlit); dist.build (lens + hlit, hdist);
            if (! block (b, lit, dist, out)) return false;
        }
        else return false;
    }
    return true;
}

inline std::vector<uint8_t> base64 (const std::string& s)
{
    std::vector<uint8_t> out;
    uint32_t acc = 0; int bits = 0;
    for (char c : s)
    {
        int v;
        if (c >= 'A' && c <= 'Z') v = c - 'A';
        else if (c >= 'a' && c <= 'z') v = c - 'a' + 26;
        else if (c >= '0' && c <= '9') v = c - '0' + 52;
        else if (c == '+') v = 62;
        else if (c == '/') v = 63;
        else continue;
        acc = (acc << 6) | (uint32_t) v; bits += 6;
        if (bits >= 8) { bits -= 8; out.push_back ((uint8_t) (acc >> bits)); }
    }
    return out;
}
} // namespace av::inflate
