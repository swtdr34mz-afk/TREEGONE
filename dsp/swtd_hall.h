/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (swtd-common) */
/* swtd_hall.h - the shared hall/plate/room reverb (header only, no plugin names).
 * The REVERB: a hall after Jon Dattorro's figure-eight tank (Effect Design 1, 1997), grown a third for a hall's size.
 * Pre-delay, four input diffusers that smear the attack into a dense wash, two cross-fed halves each with a slowly
 * moving allpass (no metallic ring, no "boing"), a damped delay and a second diffuser; the outputs taken from seven
 * points of the other half, so left and right are uncorrelated. TIME: the decay (t60, seconds), COLOUR: the damping (Hz).
 * run(): SIZE 1 is Dattorro's plate, 1.35 a hall, about 0.6 a room (prepare() with the largest SIZE wanted). */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace swtd
{
class Hall
{
public:
    /* maxSize: the largest SIZE run() will be asked for (1 = Dattorro's plate, 1.35 a hall, 0.6 a room) */
    void prepare(float rate, float maxSize = 1.6f)
    {
        sr = rate;
        const float k = sr / 29761.0f * maxSize;
        for (int i = 0; i < NB; i++) {
            len[i] = std::max(2, (int)std::lround(LEN[i] * k));
            buf[i].assign((size_t)(len[i] + EXC + 4), 0.0f);
            base[i] = LEN[i] * sr / 29761.0f;
        }
        pre.assign((size_t)(sr * 0.1f) + 4, 0.0f);
        clear();
    }
    void flush()
    {
        lp[0] = fl(lp[0]);
        lp[1] = fl(lp[1]);
        fbL = fl(fbL);
        fbR = fl(fbR);
        bw = fl(bw);
    }
    void clear()
    {
        for (auto &b : buf)
            std::fill(b.begin(), b.end(), 0.0f);
        std::fill(pre.begin(), pre.end(), 0.0f);
        std::memset(w, 0, sizeof w);
        preW = 0;
        bw = lp[0] = lp[1] = 0.0f;
        fbL = fbR = 0.0f;
    }
    /* one sample: in (mono), out yl, yr; t60 in seconds, damp in Hz */
    void run(float in, float t60, float damp, float &yl, float &yr, float size = 1.35f, float preSec = 0.022f)
    {
        const float isr = 1.0f / sr;
        for (int i = 0; i < NB; i++)
            len[i] = std::max(2, std::min((int)buf[i].size() - EXC - 4, (int)std::lround(base[i] * size)));
        sz = size;
        /* pre-delay ~ 22 ms */
        int pn = (int)pre.size(), pd = std::max(1, std::min(pn - 1, (int)(sr * preSec)));
        pre[(size_t)preW] = in;
        float x = pre[(size_t)((preW - pd + pn) % pn)];
        preW = (preW + 1) % pn;
        bw += (x - bw) * 0.72f;                              /* the input's bandwidth (a soft top) */
        x = bw;
        x = ap(0, x, 0.75f);
        x = ap(1, x, 0.75f);
        x = ap(2, x, 0.625f);
        x = ap(3, x, 0.625f);
        x = ap(12, x, 0.6f);                                 /* (two more, longer: a hall's denser start) */
        x = ap(13, x, 0.6f);
        /* the decay over one half's loop */
        float loop = (float)(len[4] + len[5] + len[6] + len[7]) * isr;
        float g = std::pow(10.0f, -1.5f * loop / std::max(t60, 0.1f));   /* (applied twice a half: each half of it) */
        g = g > 0.985f ? 0.985f : g;
        float kd = 1.0f - std::exp(-2.0f * kPi * damp * isr);
        mph += 0.62f * isr;
        if (mph >= 1.0f)
            mph -= 1.0f;
        const float ex = (float)EXC * 0.5f;
        /* left half (fed by the right's end), right half (fed by the left's) */
        float a = x + fbR * g;
        a = apMod(4, a, -0.7f, ex * (1.0f + std::sin(2.0f * kPi * mph)));
        a = dly(5, a);
        lp[0] += (a - lp[0]) * kd;
        a = ap(6, lp[0] * g, 0.5f);
        float l2 = dly(7, a);
        float b = x + fbL * g;
        b = apMod(8, b, -0.7f, ex * (1.0f + std::cos(2.0f * kPi * mph)));
        b = dly(9, b);
        lp[1] += (b - lp[1]) * kd;
        b = ap(10, lp[1] * g, 0.5f);
        float r2 = dly(11, b);
        fbL = l2;
        fbR = r2;
        /* the taps (Dattorro's table, scaled) */
        /* the diffused input itself as the hall's early part, the right through one more diffuser (no hole in the
           first tenth of a second) */
        float eR = ap(14, x, 0.6f);
        yl = 0.3f * x + 0.6f * (tap(9, 266) + tap(9, 2974) - tap(10, 1913) + tap(11, 1996) - tap(5, 1990) - tap(6, 187) - tap(7, 1066));
        yr = 0.3f * eR + 0.6f * (tap(5, 353) + tap(5, 3627) - tap(6, 1228) + tap(7, 2673) - tap(9, 2111) - tap(10, 335) - tap(11, 121));
    }

private:
    static constexpr float kPi = 3.14159265358979f;
    static float fl(float x) { return std::fabs(x) < 1e-15f ? 0.0f : x; }
    static constexpr int NB = 15, EXC = 32;
    /* 0-3 input diffusers, 4 moving allpass L, 5 delay L, 6 allpass L, 7 delay L, 8-11 the same for the right, 12-13 two more
     input diffusers, 14 the right's early diffuser */
    static constexpr float LEN[NB] = {142, 107, 379, 277, 672, 4453, 1800, 3720, 908, 4217, 2656, 3163, 557, 853, 1201};
    std::vector<float> buf[NB], pre;
    int len[NB] = {}, w[NB] = {}, preW = 0;
    float base[NB] = {}, sz = 1.35f;
    float sr = 44100.0f, bw = 0.0f, lp[2] = {}, fbL = 0.0f, fbR = 0.0f, mph = 0.0f;

    float &at(int i, int back)
    {
        int n = (int)buf[i].size();
        int p = w[i] - back;
        while (p < 0)
            p += n;
        return buf[i][(size_t)p];
    }
    void push(int i, float v)
    {
        buf[i][(size_t)w[i]] = v;
        w[i] = (w[i] + 1) % (int)buf[i].size();
    }
    float dly(int i, float v)
    {
        float y = at(i, len[i]);
        push(i, v);
        return y;
    }
    float ap(int i, float v, float k)
    {
        float z = at(i, len[i]);
        float u = v + k * z;
        push(i, u);
        return z - k * u;
    }
    float apMod(int i, float v, float k, float exc)
    {
        float d = (float)len[i] + exc;
        int i0 = (int)d;
        float f = d - (float)i0, z = at(i, i0) * (1.0f - f) + at(i, i0 + 1) * f;
        float u = v + k * z;
        push(i, u);
        return z - k * u;
    }
    float tap(int i, float n) { return at(i, std::max(1, (int)std::lround(n * sr / 29761.0f * sz))); }
};
} // namespace swtd
