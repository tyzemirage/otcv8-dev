// Ethedor (22/12/2026): AURA da loja. O brilho e gerado a partir dos pixels da propria roupa (sem sprite nova), entao
// serve em qualquer roupa, com ou sem addon, parada ou andando. Mesma conta da previa aprovada (tools/skin/auras_loja.py):
// brilho suave parado + duas ondas que saem do corpo e somem + lascas de gelo que sobem.
// So C++ puro aqui (da para compilar e testar fora do client).
#ifndef ETHEDORAURA_H
#define ETHEDORAURA_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace EthedorAura {

enum { MARGIN = 16, FRAMES = 8, FRAME_MS = 150, SPARKS = 9 };

struct Rgb { int r, g, b; };
typedef std::vector<uint8_t> Mask; // 0 ou 255, w*h

// maximo (cresce) ou minimo (encolhe) num quadrado de raio r. Passo a passo de 1 em 1: da o mesmo resultado e e rapido
template<typename F>
inline void morphStep(Mask& m, Mask& tmp, int w, int h, F f)
{
    for (int y = 0; y < h; ++y) {
        const uint8_t* s = &m[y * w];
        uint8_t* d = &tmp[y * w];
        d[0] = f(s[0], s[1]);
        d[w - 1] = f(s[w - 1], s[w - 2]);
        for (int x = 1; x < w - 1; ++x) d[x] = f(f(s[x - 1], s[x]), s[x + 1]);
    }
    for (int y = 0; y < h; ++y) {
        const uint8_t* c = &tmp[y * w];
        const uint8_t* u = y > 0 ? c - w : c;
        const uint8_t* n = y < h - 1 ? c + w : c;
        uint8_t* d = &m[y * w];
        for (int x = 0; x < w; ++x) d[x] = f(f(u[x], c[x]), n[x]);
    }
}

inline Mask morph(Mask m, int w, int h, int r, bool grow)
{
    Mask tmp(m.size());
    for (int i = 0; i < r; ++i) {
        if (grow) morphStep(m, tmp, w, h, [](uint8_t a, uint8_t b) { return a > b ? a : b; });
        else morphStep(m, tmp, w, h, [](uint8_t a, uint8_t b) { return a < b ? a : b; });
    }
    return m;
}

inline std::vector<float> blur(const std::vector<float>& in, int w, int h, float sigma)
{
    const int r = std::max<int>(1, (int)std::ceil(sigma * 2.6f));
    std::vector<float> k(r + 1), tmp(in.size(), 0.f), out(in.size(), 0.f);
    float sum = 0;
    for (int i = 0; i <= r; ++i) { k[i] = std::exp(-(i * i) / (2 * sigma * sigma)); sum += i ? 2 * k[i] : k[i]; }
    for (auto& v : k) v /= sum;
    for (int y = 0; y < h; ++y)
        for (int i = -r; i <= r; ++i) {
            const float q = k[std::abs(i)];
            const float* s = &in[y * w];
            float* d = &tmp[y * w];
            for (int x = std::max<int>(0, -i), e = std::min<int>(w, w - i); x < e; ++x) d[x] += s[x + i] * q;
        }
    for (int y = 0; y < h; ++y)
        for (int i = std::max<int>(-r, -y); i <= std::min<int>(r, h - 1 - y); ++i) {
            const float q = k[std::abs(i)];
            const float* s = &tmp[(y + i) * w];
            float* d = &out[y * w];
            for (int x = 0; x < w; ++x) d[x] += s[x] * q;
        }
    return out;
}

// pinta a cor com transparencia a (0..1) por cima do pixel (RGBA sem premultiplicar)
inline void over(std::vector<float>& px, int i, const Rgb& c, float a)
{
    if (a <= .002f) return;
    float* p = &px[i * 4];
    const float na = a + p[3] * (1 - a);
    p[0] = (c.r * a + p[0] * p[3] * (1 - a)) / na;
    p[1] = (c.g * a + p[1] * p[3] * (1 - a)) / na;
    p[2] = (c.b * a + p[2] * p[3] * (1 - a)) / na;
    p[3] = na;
}

// body = roupa no quadro atual; still = roupa parada (de onde saem as lascas, para nao pularem quando anda)
// devolve w*h*4 bytes RGBA. frame = 0..FRAMES-1
inline std::vector<uint8_t> build(const Mask& bodyRaw, const Mask& stillRaw, int w, int h, int frame, const Rgb& outer, const Rgb& inner)
{
    const float PI = 3.14159265f;
    const Mask body = morph(morph(bodyRaw, w, h, 2, true), w, h, 2, false); // fecha os vaozinhos
    std::vector<float> px(w * h * 4, 0.f);

    { // brilho suave, pulsando devagar
        const Mask m = morph(body, w, h, 2, true);
        const auto g = blur(std::vector<float>(m.begin(), m.end()), w, h, 2.6f);
        const float force = .42f + .08f * std::sin(2 * PI * frame / FRAMES);
        for (int i = 0; i < w * h; ++i) over(px, i, outer, g[i] / 255.f * force);
    }

    const float f1 = std::fmod((float)frame / FRAMES, 1.f), f2 = std::fmod((float)frame / FRAMES + .5f, 1.f);
    const float waves[2] = { std::max<float>(f1, f2), std::min<float>(f1, f2) };
    for (float t : waves) {
        const int r = 1 + (int)std::lround(6 * t);
        const Mask inside = morph(body, w, h, r - 1, true), big = morph(inside, w, h, 1, true);
        std::vector<float> ring(w * h);
        for (int i = 0; i < w * h; ++i) ring[i] = (float)(big[i] - inside[i]);
        ring = blur(ring, w, h, .6f + .5f * t);
        const Rgb c = { (int)(inner.r + (outer.r - inner.r) * t), (int)(inner.g + (outer.g - inner.g) * t), (int)(inner.b + (outer.b - inner.b) * t) };
        const float force = .95f * std::pow(1 - t, .8f) * std::min<float>(1.f, t * 6 + .35f);
        for (int i = 0; i < w * h; ++i) over(px, i, c, std::min<float>(1.f, ring[i] / 255.f) * force);
    }

    const Mask b = morph(stillRaw, w, h, 2, true), a = morph(b, w, h, 2, true);
    std::vector<int> edge;
    for (int i = 0; i < w * h; ++i) if (a[i] && !b[i]) edge.push_back(i);
    uint32_t seed = 7;
    for (int k = 0; k < SPARKS && !edge.empty(); ++k) {
        seed = seed * 1103515245u + 12345u;
        const int pos = edge[(seed >> 16) % edge.size()];
        const float t = std::fmod((float)frame / FRAMES + (float)k / SPARKS, 1.f);
        const int x = pos % w, y = pos / w - (int)std::lround(9 * t);
        const float al = std::pow(std::max<float>(0.f, std::sin(PI * t)), .7f);
        auto dot = [&](int dx, int dy, const Rgb& c, float q) {
            const int X = x + dx, Y = y + dy;
            if (X >= 0 && X < w && Y >= 0 && Y < h) over(px, Y * w + X, c, al * q);
        };
        if (t > .3f && t < .6f && k % 3 == 0) {
            dot(1, 0, outer, .5f); dot(-1, 0, outer, .5f); dot(0, 1, outer, .5f); dot(0, -1, outer, .5f);
        } else
            dot(0, 1, outer, .45f);
        dot(0, 0, inner, 1.f);
    }

    std::vector<uint8_t> out(w * h * 4);
    for (int i = 0; i < w * h; ++i) {
        for (int c = 0; c < 3; ++c) out[i * 4 + c] = (uint8_t)std::max<float>(0.f, std::min<float>(255.f, px[i * 4 + c] + .5f));
        out[i * 4 + 3] = (uint8_t)std::max<float>(0.f, std::min<float>(255.f, px[i * 4 + 3] * 255.f + .5f));
    }
    return out;
}

}

#endif
