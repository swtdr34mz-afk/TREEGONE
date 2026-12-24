/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TREEGONE) */
/* TREEGONE's engine tests, without JUCE: every factory program at three rates (finite, heard, not too loud), every
 * filter type with its resonance up (it sings), every effect, unison and the chord, the arp, the sequencer, 12
 * voices, any buffer size, the SysEx reader (a program packed as the Trigon packs it, read back). Optional: a .syx
 * file's programs, each played (engine_tests file.syx), and WAVs of the factory programs (engine_tests --wav dir). */
#include <cstdlib>
#include "Engine.h"
#include "Presets.h"
#include "stereo_check.h"
#include "Sysex.h"
#include <chrono>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace tg;

static int fails = 0;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                           \
            std::printf(__VA_ARGS__);                                                                                  \
            std::printf("\n");                                                                                         \
            fails++;                                                                                                   \
        }                                                                                                              \
    } while (0)

struct Stats {
    float peak = 0.0f, rms = 0.0f;
    bool finite = true;
};

static Stats play(Engine &e, double sr, const std::vector<int> &notes, float secs, float hold, int block = 256,
                  std::vector<float> *keep = nullptr)
{
    Stats st;
    int n = (int)(secs * sr), off = (int)(hold * sr), done = 0;
    std::vector<float> L((size_t)block), R((size_t)block);
    double acc = 0.0;
    bool released = false;
    for (int k : notes)
        e.noteOn(k, 0.8f);
    while (done < n) {
        int b = std::min(block, n - done);
        if (!released && done >= off) {
            for (int k : notes)
                e.noteOff(k);
            released = true;
        }
        e.render(L.data(), R.data(), b);
        for (int i = 0; i < b; i++) {
            if (!std::isfinite(L[(size_t)i]) || !std::isfinite(R[(size_t)i]))
                st.finite = false;
            st.peak = std::max(st.peak, std::max(std::fabs(L[(size_t)i]), std::fabs(R[(size_t)i])));
            acc += (double)L[(size_t)i] * L[(size_t)i] + (double)R[(size_t)i] * R[(size_t)i];
            if (keep) {
                keep->push_back(L[(size_t)i]);
                keep->push_back(R[(size_t)i]);
            }
        }
        done += b;
    }
    st.rms = (float)std::sqrt(acc / (2.0 * n));
    return st;
}

static void wav(const std::string &path, const std::vector<float> &lr, int sr)
{
    std::ofstream f(path, std::ios::binary);
    int n = (int)lr.size();
    auto u32 = [&](uint32_t v) { f.write((const char *)&v, 4); };
    auto u16 = [&](uint16_t v) { f.write((const char *)&v, 2); };
    f.write("RIFF", 4);
    u32(36 + (uint32_t)n * 2);
    f.write("WAVEfmt ", 8);
    u32(16);
    u16(1);
    u16(2);
    u32((uint32_t)sr);
    u32((uint32_t)sr * 4);
    u16(4);
    u16(16);
    f.write("data", 4);
    u32((uint32_t)n * 2);
    for (float x : lr) {
        int v = (int)std::lround(std::max(-1.0f, std::min(1.0f, x)) * 32767.0f);
        u16((uint16_t)(int16_t)v);
    }
}

/* a program packed as the Trigon packs it */
static std::vector<unsigned char> packTrigon(const unsigned char *b)
{
    std::vector<unsigned char> m = {0xF0, 0x01, 0x39, 0x02, 0x00, 0x05};
    for (int i = 0; i < 1024; i += 7) {
        unsigned char msb = 0;
        int n = std::min(7, 1024 - i);
        for (int j = 0; j < n; j++)
            msb |= (unsigned char)(((b[i + j] >> 7) & 1) << j);
        m.push_back(msb);
        for (int j = 0; j < n; j++)
            m.push_back(b[i + j] & 0x7F);
    }
    m.push_back(0xF7);
    return m;
}
#include <complex>
/* level (dB) of the strongest component above lo Hz vs the fundamental f0's (both from one 16k window, Hann) */
static void whistle(const std::vector<float>&x,double sr,double f0,double lo,double &ratio,double &fpk){
 int N=16384; size_t st=x.size()-N; std::vector<std::complex<double>> a(N);
 for(int i=0;i<N;i++){double w=0.5-0.5*cos(2*M_PI*i/(N-1));a[i]=x[st+i]*w;}
 // radix-2 fft
 for(int i=1,j=0;i<N;i++){int b=N>>1;for(;j&b;b>>=1)j^=b;j|=b;if(i<j)std::swap(a[i],a[j]);}
 for(int len=2;len<=N;len<<=1){double ang=-2*M_PI/len;std::complex<double> wl(cos(ang),sin(ang));
  for(int i=0;i<N;i+=len){std::complex<double> w(1);for(int j=0;j<len/2;j++){auto u=a[i+j],v=a[i+j+len/2]*w;a[i+j]=u+v;a[i+j+len/2]=u-v;w*=wl;}}}
 auto mag=[&](int k){return std::abs(a[k]);};
 int k0=(int)std::lround(f0*N/sr); double m0=0; for(int k=k0-3;k<=k0+3;k++) m0=std::max(m0,mag(k));
 double mp=0;int kp=0; for(int k=(int)(lo*N/sr);k<N/2;k++) if(mag(k)>mp){mp=mag(k);kp=k;}
 ratio=20*log10((mp+1e-12)/(m0+1e-12)); fpk=kp*sr/N;}

/* the resonance whistle (a user's report): INIT, CUTOFF and RESONANCE all the way up, DISTORTION off and full - every
 * filter type's strongest component above 9 kHz at least 20 dB under the note's */
static void testWhistle()
{
    const double sr = 48000.0;
    for (int ft = 0; ft < NFILTERTYPE; ft++)
        for (int dist : {0, 127}) {
            static Engine e;
            e.prepare(sr);
            e.setProgram(FACTORY[0]);
            e.setParam(P_F_TYPE, ft);
            e.setParam(P_CUTOFF, 164);
            e.setParam(P_RESO, 255);
            e.setParam(P_DISTORTION, dist);
            e.noteOn(60, 0.8f);
            std::vector<float> L(256), R(256), out;
            for (int b = 0; b < (int)(1.5 * sr / 256); b++) {
                e.render(L.data(), R.data(), 256);
                for (int i = 0; i < 256; i++)
                    out.push_back(L[(size_t)i] + R[(size_t)i]);
            }
            double r, f;
            whistle(out, sr, 261.63, 9000.0, r, f);
            CHECK(r < -20.0, "whistle: filter %d, distortion %d: %.0f Hz at %+.1f dB", ft, dist, f, r);
        }
    std::printf("  whistle: none above -20 dB\n");
}

int main(int argc, char **argv)
{
    testWhistle();
    /* UNISON, played fast and overlapping: one strike per key pressed, none when a key is let go
       (it used to strike again on each key let go: fast lines got extra notes trailing behind) */
    {
        static Engine u;
        u.prepare(48000.0);
        u.panic();
        Program pu = FACTORY[0];
        pu.p[P_UNISON] = 1;
        pu.p[P_KEY_MODE] = KM_LAST_R;
        u.setProgram(pu);
        u.setVoices(12);
        const long s0 = u.voiceStarts(0);
        static float bl[48], br[48];
        auto run_ = [&](int frames) { for (int f = 0; f < frames; f += 48) u.render(bl, br, 48); };
        const int line[6] = {48, 50, 52, 53, 55, 57};
        for (int i = 0; i < 6; i++) {
            u.noteOn(line[i], 0.8f);
            run_(2400);
            if (i > 0)
                u.noteOff(line[i - 1]);          /* (legato: the last key let go after the next one) */
            run_(2400);
        }
        u.noteOff(line[5]);
        run_(24000);
        const long strikes = u.voiceStarts(0) - s0;
        CHECK(strikes <= 6, "unison played fast: %ld strikes for 6 keys", strikes);
    }

    auto eng = std::make_unique<Engine>();
    Engine &e = *eng;

    /* osc 2 / 3 PITCH on the 3-digit display: fits all the way and never jumps (RossoRacer's report) */
    for (int p : {P_O2_PITCH, P_O3_PITCH}) {
        float last = -1e9f;
        for (int v = 0; v <= 254; v++) {
            char t[8];
            paramShort(p, v, t, sizeof t);
            int digits = 0;
            for (const char *c = t; *c; c++)
                digits += *c != '.';
            float shown = (float)std::atof(t);
            CHECK(digits <= 3, "pitch %d shows '%s' (too long)", v, t);
            CHECK(shown >= last - 0.051f, "pitch %d shows '%s' after %.1f (jumps back)", v, t, last);
            last = shown;
        }
        char t[8];
        paramShort(p, 188, t, sizeof t);
        CHECK(std::strcmp(t, "0.0") == 0, "pitch in tune shows '%s'", t);
    }

    /* every factory program, three rates */
    std::vector<Program> ALL(FACTORY, FACTORY + NFACTORY);
    ALL.insert(ALL.end(), LEGACY, LEGACY + NLEGACY);
    CHECK(NFACTORY == 4 && std::strcmp(FACTORY[0].name, "Init Patch") == 0 && NLEGACY > 16, "factory: INIT + 3 SIGNATURE, legacy kept");
    for (double sr : {44100.0, 48000.0, 96000.0})
        for (int i = 0; i < (int)ALL.size(); i++) {
            e.prepare(sr);
            e.setProgram(ALL[i]);
            if (ALL[i].seq.length)
                e.seqPlay(true);
            Stats s = play(e, sr, {48, 55, 60, 64}, 3.0f, 2.0f);
            CHECK(s.finite, "%s at %.0f: not finite", ALL[i].name, sr);
            CHECK(s.peak > 0.02f, "%s at %.0f: silent (%f)", ALL[i].name, sr, s.peak);
            CHECK(s.peak < 2.5f, "%s at %.0f: too loud (%f)", ALL[i].name, sr, s.peak);
            if (sr == 48000.0)
                std::printf("  %-18s peak %.3f  rms %.3f\n", ALL[i].name, s.peak, s.rms);
            e.panic();
        }

    /* each filter, resonance up, no oscillator: it sings */
    for (int ft = 0; ft < NFILTERTYPE; ft++) {
        Program p;
        programInit(p);
        p.p[P_F_TYPE] = (int16_t)ft;
        p.p[P_O1_LEVEL] = 0;
        p.p[P_CUTOFF] = 90;
        p.p[P_RESO] = 255;
        e.prepare(48000.0);
        e.setProgram(p);
        Stats s = play(e, 48000.0, {60}, 1.5f, 1.4f);
        CHECK(s.finite && s.peak < 3.0f, "filter %d: %f", ft, s.peak);
        CHECK(s.rms > 0.005f, "filter %d does not self-oscillate (rms %f)", ft, s.rms);
        std::printf("  filter %-18s self-osc rms %.3f peak %.3f\n", FILTERTYPE_NAME[ft], s.rms, s.peak);
        p.p[P_POLE2] = 1;
        e.setProgram(p);
        s = play(e, 48000.0, {60}, 0.8f, 0.7f);
        CHECK(s.finite && s.peak < 3.0f, "filter %d 2-pole: %f", ft, s.peak);
    }

    /* every effect in both slots, with a saw */
    for (int t = 0; t < NFXTYPE; t++) {
        Program p;
        programInit(p);
        p.p[P_FXB_TYPE] = (int16_t)t;
        p.p[P_FXB_MIX] = 100;
        p.p[P_FXB_P1] = 200;
        p.p[P_FXB_P2] = 120;
        if (t < NFXTYPE_A) {
            p.p[P_FXA_TYPE] = (int16_t)t;
            p.p[P_FXA_MIX] = 90;
        }
        e.prepare(44100.0);
        e.setProgram(p);
        Stats s = play(e, 44100.0, {57, 64}, 3.0f, 0.5f);
        CHECK(s.finite && s.peak < 3.0f && s.peak > 0.02f, "fx %s: peak %f", FXTYPE_NAME[t], s.peak);
    }

    /* unison and the chord memory, 12 voices, the arp, the sequencer, odd buffer sizes */
    {
        Program p = LEGACY[NSIGNATURE - 3 + 0];
        p.p[P_UNISON] = 1;
        p.p[P_UNI_VOICES] = 6;
        p.chord[0] = 0;
        p.chord[1] = 4;
        p.chord[2] = 7;
        e.prepare(48000.0);
        e.setVoices(12);
        e.setProgram(p);
        Stats s = play(e, 48000.0, {60, 62, 65}, 1.0f, 0.6f, 17);
        CHECK(s.finite && s.peak > 0.02f && s.peak < 2.5f, "chord unison: %f", s.peak);
        CHECK(e.voicesSounding() <= 12, "voices");
        p.p[P_UNISON] = 0;
        p.p[P_ARP_ON] = 1;
        e.setProgram(p);
        s = play(e, 48000.0, {60, 64, 67, 71, 72, 76, 79, 83}, 2.0f, 1.5f, 1);
        CHECK(s.finite && s.peak > 0.02f, "arp");
        e.setVoices(6);
        e.setProgram(LEGACY[NSIGNATURE - 3 + 11]);
        e.seqPlay(true);
        s = play(e, 48000.0, {}, 2.0f, 2.0f, 333);
        CHECK(s.finite && s.peak > 0.02f, "sequencer: %f", s.peak);
        e.seqPlay(false);
    }

    /* LOW SPLIT: under the split point one more voice (mono, its octave), the six above as before; legato glide; off
     * lets it go */
    {
        Program p = LEGACY[NSIGNATURE - 3 + 0];
        p.p[P_SPLIT_ON] = 1;
        p.p[P_SPLIT_POINT] = 48;
        p.p[P_SPLIT_OCT] = 1;
        p.p[P_SPLIT_GLIDE] = 60;
        e.prepare(48000.0);
        e.setVoices(6);
        e.setProgram(p);
        for (int k : {60, 64, 67, 71, 72, 76})
            e.noteOn(k, 0.8f);
        e.noteOn(36, 0.9f);
        e.noteOn(40, 0.9f);                      /* (legato: the same voice glides) */
        std::vector<float> L(4800), R(4800);
        e.render(L.data(), R.data(), 4800);
        CHECK(e.voicesSounding() == 7, "split +1 voice: %d sounding", e.voicesSounding());
        CHECK(e.splitSounding(), "the split voice sounds");
        e.setParam(P_SPLIT_EXTRA, 0);
        e.noteOff(36);
        e.noteOff(40);
        for (int k : {60, 64, 67, 71, 72, 76})
            e.noteOff(k);
        e.render(L.data(), R.data(), 4800);
        Stats s = play(e, 48000.0, {36, 60, 64, 67, 71, 72, 76}, 1.0f, 0.8f, 64);
        CHECK(s.finite && s.peak < 2.5f, "split: %f", s.peak);
        e.setParam(P_SPLIT_ON, 0);
        e.render(L.data(), R.data(), 4800);
        play(e, 48000.0, {}, 3.0f, 0.0f);
        CHECK(e.voicesSounding() == 0, "all let go: %d", e.voicesSounding());
    }

    /* the SysEx reader: a made-up Trigon program, packed, read back */
    {
        unsigned char b[1024] = {};
        b[0] = 1;
        b[3] = 193;
        b[5] = 1;
        b[17] = 100;
        b[29] = 77;
        b[30] = 200;
        b[36] = 180;
        b[45] = 127;
        b[49] = 3;
        b[50] = 11;
        b[98] = 133;
        b[108] = 0;
        b[109] = 7;
        for (int i = 110; i < 114; i++)
            b[i] = 127;
        std::memcpy(b + 116, "Test Patch          ", 20);
        b[137] = 60;
        b[137 + 64] = 128 + 100;
        b[138] = 62;
        b[138 + 64] = 128;
        auto m = packTrigon(b);
        CHECK(m.size() == 1178, "packed size %d", (int)m.size());
        auto ps = readSyx(m.data(), m.size());
        CHECK(ps.size() == 1, "read %d", (int)ps.size());
        if (ps.size() == 1) {
            const Program &p = ps[0].prog;
            CHECK(std::string(p.name) == "Test Patch", "name '%s'", p.name);
            CHECK(p.p[P_O2_PITCH] == 193 && p.p[P_CUTOFF] == 77 && p.p[P_RESO] == 200 && p.p[P_F_ENV_AMT] == 180, "params");
            CHECK(p.p[P_FXA_TYPE] == 3 && p.p[P_FXB_TYPE] == 11 && p.p[P_BPM] == 133, "fx, bpm");
            CHECK(p.chord[1] == 7 && p.chord[2] == -1, "chord");
            CHECK(p.seq.length == 2 && p.seq.note[0][0] == 62 && p.seq.vel[0][0] == 100 && p.seq.note[1][0] == PN_REST, "seq");
            CHECK(ps[0].bank == 0 && ps[0].number == 5, "place");
        }
    }

    /* the CPU: six voices of three saws, HIGH, at 48 kHz */
    {
        e.prepare(48000.0);
        e.setQuality(1);
        e.setProgram(LEGACY[NSIGNATURE - 3 + 0]);
        auto t0 = std::chrono::steady_clock::now();
        play(e, 48000.0, {48, 52, 55, 60, 64, 67}, 10.0f, 9.0f);
        double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("  CPU: 10 s of six voices (HIGH) in %.3f s (%.1f %% of a core)\n", s, s * 10.0);
    }

    /* a .syx file: each program read and played; --wav dir: the factory programs as WAVs */
    for (int a = 1; a < argc; a++) {
        std::string arg = argv[a];
        if (arg == "--wav" && a + 1 < argc) {
            std::string dir = argv[++a];
            for (int i = 0; i < NFACTORY; i++) {
                std::vector<float> lr;
                e.prepare(48000.0);
                e.setProgram(FACTORY[i]);
                if (FACTORY[i].seq.length)
                    e.seqPlay(true);
                play(e, 48000.0, {48, 55, 60, 64}, 4.0f, 2.5f, 256, &lr);
                e.panic();
                char nm[64];
                std::snprintf(nm, sizeof nm, "%s/%02d.wav", dir.c_str(), i + 1);
                wav(nm, lr, 48000);
            }
            continue;
        }
        std::ifstream f(arg, std::ios::binary);
        std::vector<unsigned char> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        auto ps = readSyx(d.data(), d.size());
        std::printf("  %s: %d programs\n", arg.c_str(), (int)ps.size());
        float worst = 0.0f;
        int silent = 0;
        for (auto &sp : ps) {
            e.prepare(48000.0);
            e.setProgram(sp.prog);
            Stats s = play(e, 48000.0, {48, 55, 60, 64}, 2.0f, 1.5f);
            CHECK(s.finite, "%s: not finite", sp.prog.name);
            if (s.peak > worst)
                worst = s.peak;
            if (s.peak < 0.01f)
                silent++;
            if (s.peak > 2.0f)
                std::printf("    loud: %03d %s %.2f\n", sp.bank * 100 + sp.number, sp.prog.name, s.peak);
            e.panic();
        }
        std::printf("  loudest %.2f, near silent %d\n", worst, silent);
    }

    /* the amp envelope's RELEASE all the way up: the note still sounds a second after the key (a release cut short
       was a bug in SUPER GEMEIN - this keeps it from coming back) */
    {
        Engine e;
        e.prepare(44100.0);
        Program p;
        programInit(p);
        for (int k : {P_A_SUS, P_A_REL}) p.p[k] = (int16_t)PARAMS[k].hi;
        e.setProgram(p);
        std::vector<float> bl(256), br(256);
        auto go = [&](int n, double *sum) { for (int d = 0; d < n; d += 256) { int m = std::min(256, n - d); e.render(bl.data(), br.data(), m); if (sum) for (int i = 0; i < m; i++) *sum += (double)bl[i] * bl[i] + (double)br[i] * br[i]; } };
        go(4410, nullptr);
        e.noteOn(60, 0.8f);
        go(22050, nullptr);
        e.noteOff(60);
        go(44100, nullptr);                              /* one second after the key */
        double s2 = 0;
        go(4410, &s2);
        double rms = std::sqrt(s2 / (2 * 4410));
        std::printf("  release max: rms %.4f a second after the key\n", rms);
        CHECK(rms > 0.001, "amp RELEASE at max: silent a second after the key (%.5f)", rms);
    }
    /* a patch change while keys are held: letting go ends every note (a bug SCH1T had - Phillix, Discord). Compared
       with the same keys on the new patch alone, so a patch that rings on by design does not count */
    {
        Engine e;
        e.prepare(48000.0);
        std::vector<float> bl(256), br(256);
        auto go = [&](int n) { for (int d = 0; d < n; d += 256) e.render(bl.data(), br.data(), std::min(256, n - d)); };
        const int N = NFACTORY;
        for (int k = 0; k < N; k++) {
            e.panic(); go(256);
            e.setProgram(FACTORY[k]);
            e.noteOn(60, 0.8f); e.noteOn(64, 0.8f);
            go(4800);
            e.setProgram(FACTORY[(k + 1) % N]);
            go(2400);
            e.noteOff(60); e.noteOff(64);
            go(48000 * 12);
            int a = e.voicesSounding();
            e.panic(); go(256);
            e.setProgram(FACTORY[(k + 1) % N]);
            e.noteOn(60, 0.8f); e.noteOn(64, 0.8f);
            go(7200);
            e.noteOff(60); e.noteOff(64);
            go(48000 * 12);
            int b = e.voicesSounding();
            CHECK(a <= b, "patch %d -> %d while keys are held: %d voices still sound (%d without the change)", k, (k + 1) % N, a, b);
        }
    }
#define PSET(p, k, v) (p).p[k] = (int16_t)(v)
#define ESET(e, k, v) (e).setParam(k, v)

    /* crackle and NaN check (as pluginval does): every parameter at random, programs and automation; a NaN fails */
    {
        uint32_t seed = 0x1234567u;
        auto rnd = [&seed](int lo, int hi) { seed = seed * 1664525u + 1013904223u; return lo + (int)((seed >> 8) % (uint32_t)(hi - lo + 1)); };
        int nanAt = -1;
        std::vector<float> L(64), R(64);
        for (int it = 0; it < 120; it++) {
            Engine e;
            e.prepare(48000.0);
            Program p = FACTORY[it % NFACTORY];
            if (it >= 30)
                for (int k = 0; k < NPARAM; k++) PSET(p, k, rnd(PARAMS[k].lo, PARAMS[k].hi));
            e.setProgram(p);
            e.noteOn(48, 0.9f); e.noteOn(55, 0.9f); e.noteOn(60, 0.9f); e.noteOn(64, 0.9f);
            for (int b = 0; b < 48000 / 64; b++) {
                if (b > 100 && (b % 4) == 0) { int k = rnd(0, NPARAM - 1); ESET(e, k, rnd(PARAMS[k].lo, PARAMS[k].hi)); }
                e.render(L.data(), R.data(), 64);
                for (int i = 0; i < 64; i++)
                    if ((!std::isfinite(L[i]) || !std::isfinite(R[i])) && nanAt < 0) nanAt = it;
            }
        }
        CHECK(nanAt < 0, "fuzz: NaN or infinity (run %d)", nanAt);
    }
    /* the same at the sample rates and block sizes pluginval uses (the NaN it found once, 1.6.x) */
    {
        uint32_t seed = 0xC0FFEEu;
        auto rnd = [&seed](int lo, int hi) { seed = seed * 1664525u + 1013904223u; return lo + (int)((seed >> 8) % (uint32_t)(hi - lo + 1)); };
        const double SRS[5] = {22050.0, 44100.0, 48000.0, 96000.0, 192000.0};
        const int BLK[5] = {1, 7, 64, 511, 2048};
        int nanAt = -1;
        std::vector<float> L(2048), R(2048);
        for (int it = 0; it < 200 && nanAt < 0; it++) {
            Engine e;
            const double sr = SRS[it % 5];
            const int blk = BLK[(it / 5) % 5];
            e.prepare(sr);
            Program p = FACTORY[it % NFACTORY];
            for (int k = 0; k < NPARAM; k++) PSET(p, k, rnd(PARAMS[k].lo, PARAMS[k].hi));
            e.setProgram(p);
            for (int n = 0; n < 6; n++) e.noteOn(rnd(0, 127), (float)rnd(1, 127) / 127.0f);
            const int total = (int)(sr * 0.5);
            for (int done = 0; done < total && nanAt < 0; done += blk) {
                if (rnd(0, 7) == 0) { int k = rnd(0, NPARAM - 1); ESET(e, k, rnd(PARAMS[k].lo, PARAMS[k].hi)); }
                if (rnd(0, 63) == 0) e.noteOff(rnd(0, 127));
                e.render(L.data(), R.data(), blk);
                for (int i = 0; i < blk; i++)
                    if (!std::isfinite(L[i]) || !std::isfinite(R[i])) {
                        nanAt = it;
                        break;
                    }
            }
        }
        CHECK(nanAt < 0, "fuzz (rates, blocks): NaN or infinity (run %d)", nanAt);
    }
    /* the same as a host does it to one instance: prepared again at another rate while notes sound, any block size,
       parameters often at their ends, MPE, bend, wheel, pressure, sustain, hold and the host clock in between
       (pluginval does all of this; its NaN of 2026-12-01 was the SVF resonance below zero, fixed in 1.7.0) */
    {
        uint32_t seed = 0xD1CE5u;
        auto rnd = [&seed](int lo, int hi) { seed = seed * 1664525u + 1013904223u; return lo + (int)((seed >> 8) % (uint32_t)(hi - lo + 1)); };
        const double SRS[8] = {22050.0, 32000.0, 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0};
        int nanAt = -1;
        std::vector<float> L(4096), R(4096);
        for (int it = 0; it < 60 && nanAt < 0; it++) {
            Engine e;
            Program p = FACTORY[it % NFACTORY];
            for (int k = 0; k < NPARAM; k++) PSET(p, k, rnd(PARAMS[k].lo, PARAMS[k].hi));
            e.setProgram(p);
            e.setVoices(rnd(0, 1) ? 12 : 6);
            e.setQuality(rnd(0, 1));
            e.setMpe(rnd(0, 3) == 0);
            for (int pr = 0; pr < 3 && nanAt < 0; pr++) {
                const double sr = SRS[rnd(0, 7)];
                e.prepare(sr);
                for (int n = rnd(1, 10); n > 0; n--) { e.noteChannel(rnd(0, 16)); e.noteOn(rnd(0, 127), (float)rnd(0, 127) / 127.0f); }
                const int total = (int)(sr * 0.4);
                for (int done = 0; done < total && nanAt < 0;) {
                    const int blk = rnd(0, 3) == 0 ? rnd(1, 4096) : (1 << rnd(0, 12));
                    switch (rnd(0, 15)) {
                    case 0: case 1: case 2: case 3: {
                        int k = rnd(0, NPARAM - 1);
                        ESET(e, k, rnd(0, 2) ? rnd(PARAMS[k].lo, PARAMS[k].hi) : (rnd(0, 1) ? PARAMS[k].lo : PARAMS[k].hi));
                        break;
                    }
                    case 4: e.noteOn(rnd(0, 127), (float)rnd(0, 127) / 127.0f); break;
                    case 5: e.noteOff(rnd(0, 127)); break;
                    case 6: e.bend((float)rnd(-100, 100) / 100.0f); break;
                    case 7: e.modWheel((float)rnd(0, 100) / 100.0f); break;
                    case 8: e.pressure((float)rnd(0, 100) / 100.0f); break;
                    case 9:
                        e.mpeBend(rnd(0, 16), (float)rnd(-100, 100) / 100.0f);
                        e.mpeSlide(rnd(0, 16), (float)rnd(0, 100) / 100.0f);
                        e.mpePressure(rnd(0, 16), (float)rnd(0, 100) / 100.0f);
                        break;
                    case 10: e.sustain(rnd(0, 1) != 0); break;
                    case 11: e.host(rnd(0, 1) != 0, rnd(0, 10000) / 7.0, rnd(20, 300), rnd(0, 1) != 0); break;
                    case 12:
                        if (rnd(0, 20) == 0) {
                            for (int k = 0; k < NPARAM; k++) PSET(p, k, rnd(PARAMS[k].lo, PARAMS[k].hi));
                            e.setProgram(p);
                        }
                        break;
                    case 13: if (rnd(0, 10) == 0) e.hold(rnd(0, 1) != 0); break;
                    default: break;
                    }
                    e.render(L.data(), R.data(), blk);
                    for (int i = 0; i < blk; i++)
                        if (!std::isfinite(L[i]) || !std::isfinite(R[i])) {
                            nanAt = it;
                            break;
                        }
                    done += blk;
                }
            }
        }
        CHECK(nanAt < 0, "fuzz (one instance, re-prepared, MPE, ends): NaN or infinity (run %d)", nanAt);
    }
    /* clicks: a switch while a chord sounds (a wave, the effect on/off, its type, a cutoff jump). Measured as the
       hiss of the change (the 2nd difference's energy in 1.3 ms windows) in its first 15 ms against the sound's
       usual (the brighter of before and after: a glide from one to the other is no click) - a click is a burst */
    {
        struct Ev { const char *what; int p, from, to; };
        const Ev evs[] = {
            {"DISTORTION", P_DISTORTION, 0, PARAMS[P_DISTORTION].hi}, {"FDBK DRIVE", P_FDBK_DRIVE, 0, PARAMS[P_FDBK_DRIVE].hi},
            {"WAVE", P_O1_SAW, 0, 127}, {"FX ON", P_FX_ON, 0, 1}, {"FX OFF", P_FX_ON, 1, 0},
                          {"FX TYPE", P_FXA_TYPE, FX_DDL, FX_CHORUS}, {"CUTOFF jump", P_CUTOFF, 120, 60}};
        float worst = 0.0f;
        const char *worstWhat = "";
        for (const auto &ev : evs) {
            Engine e;
            e.prepare(48000.0);
            Program p = LEGACY[NSIGNATURE - 3 + 0];
            PSET(p, ev.p, ev.from);
            if (ev.p == P_FXA_TYPE) PSET(p, P_FX_ON, 1);
            if (ev.p == P_FX_ON || ev.p == P_FXA_TYPE) { PSET(p, P_FXA_MIX, 100); PSET(p, P_FXA_TYPE, FX_CHORUS); }
            if (ev.p == P_FXA_TYPE) PSET(p, P_FXA_TYPE, ev.from);
            e.setProgram(p);
            e.noteOn(48, 0.9f); e.noteOn(55, 0.9f); e.noteOn(60, 0.9f);
            std::vector<float> L(48000), R(48000);
            const int W = 64;
            auto hf = [&](int w) { double s = 0; for (int i = w * W + 2; i < (w + 1) * W; i++) { float a = L[i] - 2 * L[i - 1] + L[i - 2], b = R[i] - 2 * R[i - 1] + R[i - 2]; s += a * a + b * b; } return s; };
            e.render(L.data(), R.data(), 24000);
            e.render(L.data(), R.data(), 1777);    /* (off the half second: not where an echo of the first notes lands) */
            std::vector<double> before;
            for (int w = 0; w < 1777 / W; w++) before.push_back(hf(w));
            double bmax = *std::max_element(before.begin(), before.end());
            std::nth_element(before.begin(), before.begin() + before.size() / 2, before.end());
            ESET(e, ev.p, ev.to);
            e.render(L.data(), R.data(), 4800);
            double burst = 0;
            for (int w = 0; w < 720 / W + 1; w++) burst = std::max(burst, hf(w));
            std::vector<double> later;
            for (int w = 1440 / W; w < 3840 / W; w++) later.push_back(hf(w));
            double lmax = *std::max_element(later.begin(), later.end());
            std::nth_element(later.begin(), later.begin() + later.size() / 2, later.end());
            double usual = std::max({later[later.size() / 2], before[before.size() / 2], bmax / 4, lmax / 4}) + 1e-9;   /* (a sharp or driven wave has a burst every period: a click must stand out of those) */
            float ratio = (float)(burst / usual);
            std::printf("  click %-12s %.1f x\n", ev.what, ratio);
            if (ratio > worst) { worst = ratio; worstWhat = ev.what; }
        }
        std::printf("  clicks: worst %s %.1f x the sound's usual hiss\n", worstWhat, worst);
        CHECK(worst < 20.0f, "a click: %s, %.1f x the sound's usual hiss", worstWhat, worst);
    }
#undef PSET
#undef ESET
    /* MPE: a note's own bend and slide (on its channel) move that note only; another channel leaves it alone; with
       MPE off a bend on any channel moves every note, as before */
    {
        auto render = [&](bool mpe, int bendCh, int slideCh) {
            Engine e;
            e.prepare(48000.0); e.setProgram(LEGACY[NSIGNATURE - 3 + 0]); e.host(false, 0.0, 120.0, false);
            e.setMpe(mpe);
            e.noteChannel(3);
            e.noteOn(60, 0.8f);
            e.noteChannel(0);
            if (bendCh) e.mpeBend(bendCh, 0.5f);
            if (slideCh) e.mpeSlide(slideCh, 1.0f);
            std::vector<float> L(24000), R(24000);
            for (int i = 0; i < 24000; i += 256) e.render(L.data() + i, R.data() + i, std::min(256, 24000 - i));
            return L;
        };
        auto diff = [](const std::vector<float> &a, const std::vector<float> &b) {
            double d = 0;
            for (size_t i = 0; i < a.size(); i++) d += std::fabs((double)a[i] - b[i]);
            return d;
        };
        auto plain = render(true, 0, 0);
        double other = diff(plain, render(true, 2, 0)) + diff(plain, render(true, 0, 2));
        double own = diff(plain, render(true, 3, 0)), slide = diff(plain, render(true, 0, 3));
        double off = diff(render(false, 0, 0), render(false, 2, 0));
        std::printf("  MPE: own bend %.2f, own slide %.2f, other channel %.6f, MPE off %.2f\n", own, slide, other, off);
        CHECK(other < 1e-6, "MPE: bend/slide on another channel moved the note (%.6f)", other);
        CHECK(own > 1.0, "MPE: the note's own bend did nothing (%.3f)", own);
        CHECK(slide > 0.1, "MPE: the note's own slide did nothing (%.3f)", slide);
        CHECK(off > 1.0, "MPE off: a bend should move every note (%.3f)", off);
    }
    /* the hardware link: TREEGONE's sound onto a Trigon's bytes. Nothing moves when nothing changed, one knob moves its
     * own byte, an unknown byte stays, and every factory program comes back as it was */
    {
        std::vector<unsigned char> base(1024, 0);
        base[29] = 120; base[17] = 100; base[5] = 1; base[45] = 127; base[700] = 77;
        Program a;
        CHECK(trigonFromRaw(base, a), "hw: a program from the bytes");
        CHECK(trigonToRaw(a, base) == base, "hw: the same sound sent back changed bytes");
        Program b = a;
        b.p[P_RESO] = (int16_t)(a.p[P_RESO] + 30);
        auto moved = trigonToRaw(b, base);
        int changed = 0;
        for (size_t k = 0; k < base.size(); k++)
            changed += moved[k] != base[k];
        CHECK(changed == 1 && moved[30] == (unsigned char)b.p[P_RESO] && moved[700] == 77, "hw: one knob moved %d bytes", changed);
        int bad = 0;
        for (int i = 0; i < NFACTORY; i++) {
            Program back;
            trigonFromRaw(trigonToRaw(FACTORY[i], base), back);
            for (int q = 0; q < NPARAM; q++)
                if (q != P_SEQ_ON && q != P_F_TYPE && q != P_SVF_MODE && back.p[q] != FACTORY[i].p[q] && bad++ < 6)
                    std::printf("  hw: %s param %d: %d -> %d\n", FACTORY[i].name, q, FACTORY[i].p[q], back.p[q]);
        }
        CHECK(bad == 0, "hw: %d factory values changed on the way to the Trigon and back", bad);   /* (the SVF is TREEGONE's own) */
    }
    /* VCM: off = the sound as before; on = the voices differ, and the same voice sounds the same again */
    {
        auto grab = [](float amt) {
            auto w = std::make_unique<Engine>();
            w->prepare(48000.0);
            w->setVcm(amt);
            w->setProgram(LEGACY[NSIGNATURE - 3 + 0]);
            w->noteOn(60, 0.8f);
            w->noteOn(64, 0.8f);
            w->noteOn(67, 0.8f);
            std::vector<float> L(24000), R(24000);
            for (int i = 0; i < 24000; i += 256) w->render(L.data() + i, R.data() + i, std::min(256, 24000 - i));
            return L;
        };
        auto a = grab(0.0f), b = grab(1.0f), c = grab(1.0f);
        double d1 = 0, d2 = 0;
        for (size_t i = 0; i < a.size(); i++) { d1 += std::fabs(a[i] - b[i]); d2 += std::fabs(b[i] - c[i]); }
        std::printf("  VCM: off vs on %.3f, on vs on again %.6f\n", d1, d2);
        CHECK(d1 > 0.5, "VCM on must change the sound");
        CHECK(d2 == 0.0, "VCM must be repeatable");
    }
    /* the BBD's echoes: left and right at the same time (a late right side combs in mono), and still wide */
    {
        Fx fx;
        fx.prepare(48000.0f);
        std::vector<float> eL(96000), eR(96000);
        uint32_t sd = 1;
        for (int i = 24000; i < 26400; i++)      /* 50 ms of noise, once the time has settled */
            eL[(size_t)i] = eR[(size_t)i] = 0.3f * rndF(sd);
        for (int i = 0; i < 96000; i += 16) {
            fx.set(FX_BBD, 127.0f, 128.0f, 80.0f, false, 0, 120.0f, 0.0f);
            fx.process(&eL[(size_t)i], &eR[(size_t)i], 16);
        }
        const double late = rightLateMs(eL, eR, 48000, 26400, 60000);
        const StereoCheck c = stereoCheck(eL, eR, 48000, 0, 26400);
        std::printf("  echoes: right %.2f ms late, correlation %.2f\n", late, c.corr);
        CHECK(std::fabs(late) < 0.05 && c.corr > 0.4 && c.corr < 0.97, "the echoes: %.2f ms apart, correlation %.2f", late, c.corr);
    }
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
