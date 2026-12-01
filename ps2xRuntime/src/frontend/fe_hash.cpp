#include "frontend/fe_hash.h"

#include <algorithm>
#include <cstdio>
#include <vector>

#if !defined(PS2X_NO_FFMPEG)
// FFmpeg's public headers carry no extern "C" guard of their own, so the symbols come out
// C++-mangled and the import libs cannot resolve them (same wrap as ps2_fmv_override.cpp).
extern "C" {
#include <libavutil/mem.h>
#include <libavutil/sha.h>
}
#else
#include <array>
#include <cstdint>
#include <cstring>
#endif

namespace fe
{
#if !defined(PS2X_NO_FFMPEG)
    Sha256::Sha256()
    {
        struct AVSHA *ctx = av_sha_alloc();
        if (ctx && av_sha_init(ctx, 256) == 0)
        {
            m_ctx = ctx;
            m_ok = true;
        }
        else if (ctx)
        {
            av_free(ctx);
        }
    }

    Sha256::~Sha256()
    {
        if (m_ctx)
            av_free(m_ctx);
    }

    void Sha256::update(const char *data, std::size_t size)
    {
        if (m_ok)
            av_sha_update((struct AVSHA *)m_ctx, (const uint8_t *)data, size);
    }

    std::string Sha256::finalHex()
    {
        if (!m_ok)
            return {};
        unsigned char digest[32];
        av_sha_final((struct AVSHA *)m_ctx, digest);
        m_ok = false;
        m_ctx = nullptr;

        char hex[65];
        for (int i = 0; i < 32; ++i)
            std::snprintf(hex + i * 2, 3, "%02x", digest[i]);
        return hex;
    }

#else
    // [ps5] Build without FFmpeg (PS5): a small portable SHA-256 (FIPS 180-4) behind the same class,
    // so the disc ELF check keeps working.
    namespace
    {
        struct Sha256State
        {
            std::array<uint32_t, 8> h{0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                      0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
            std::array<uint8_t, 64> block{};
            std::size_t used = 0;
            uint64_t totalBytes = 0;
        };

        constexpr std::array<uint32_t, 64> kRound{
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
            0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
            0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
            0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
            0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
            0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
            0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
            0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};

        constexpr uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

        void compress(Sha256State &st, const uint8_t *p)
        {
            uint32_t w[64];
            for (int i = 0; i < 16; ++i)
                w[i] = (uint32_t(p[i * 4]) << 24) | (uint32_t(p[i * 4 + 1]) << 16) |
                       (uint32_t(p[i * 4 + 2]) << 8) | uint32_t(p[i * 4 + 3]);
            for (int i = 16; i < 64; ++i)
            {
                const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
                const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
                w[i] = w[i - 16] + s0 + w[i - 7] + s1;
            }
            uint32_t a = st.h[0], b = st.h[1], c = st.h[2], d = st.h[3];
            uint32_t e = st.h[4], f = st.h[5], g = st.h[6], h = st.h[7];
            for (int i = 0; i < 64; ++i)
            {
                const uint32_t t1 = h + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + kRound[i] + w[i];
                const uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
                h = g; g = f; f = e; e = d + t1;
                d = c; c = b; b = a; a = t1 + t2;
            }
            st.h[0] += a; st.h[1] += b; st.h[2] += c; st.h[3] += d;
            st.h[4] += e; st.h[5] += f; st.h[6] += g; st.h[7] += h;
        }
    }

    Sha256::Sha256() : m_ctx(new Sha256State()), m_ok(true) {}

    Sha256::~Sha256() { delete static_cast<Sha256State *>(m_ctx); }

    void Sha256::update(const char *data, std::size_t size)
    {
        if (!m_ok)
            return;
        auto &st = *static_cast<Sha256State *>(m_ctx);
        const auto *p = reinterpret_cast<const uint8_t *>(data);
        st.totalBytes += size;
        while (size > 0)
        {
            const std::size_t take = std::min(size, st.block.size() - st.used);
            std::memcpy(st.block.data() + st.used, p, take);
            st.used += take;
            p += take;
            size -= take;
            if (st.used == st.block.size())
            {
                compress(st, st.block.data());
                st.used = 0;
            }
        }
    }

    std::string Sha256::finalHex()
    {
        if (!m_ok)
            return {};
        auto &st = *static_cast<Sha256State *>(m_ctx);
        const uint64_t bits = st.totalBytes * 8;
        st.block[st.used++] = 0x80;
        if (st.used > 56)
        {
            std::memset(st.block.data() + st.used, 0, st.block.size() - st.used);
            compress(st, st.block.data());
            st.used = 0;
        }
        std::memset(st.block.data() + st.used, 0, 56 - st.used);
        for (int i = 0; i < 8; ++i)
            st.block[56 + i] = uint8_t(bits >> (56 - 8 * i));
        compress(st, st.block.data());
        m_ok = false;

        char hex[65];
        for (int i = 0; i < 8; ++i)
            std::snprintf(hex + i * 8, 9, "%08x", st.h[i]);
        return hex;
    }

#endif

    std::string sha256Hex(const std::filesystem::path &file, bool &ok)
    {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(file, ec))
        {
            ok = false;
            return {};
        }
        std::FILE *f = std::fopen(file.string().c_str(), "rb");
        if (!f)
        {
            ok = false;
            return {};
        }

        Sha256 hash;
        std::vector<char> buf(256 * 1024);
        for (;;)
        {
            const std::size_t n = std::fread(buf.data(), 1, buf.size(), f);
            if (n == 0)
                break;
            hash.update(buf.data(), n);
        }
        std::fclose(f);

        ok = hash.valid();
        return hash.finalHex();
    }
}
