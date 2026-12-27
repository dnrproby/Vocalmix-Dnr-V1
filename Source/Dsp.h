#pragma once
// Motor DSP. C++ puro (sin JUCE) para poder probarlo aislado.
// prepare() reserva memoria; process() no reserva nada.
#include <vector>
#include "Model.h"

namespace vm
{
constexpr float kPi = 3.14159265358979f;

struct Frame { float l = 0.0f, r = 0.0f; };

inline Frame operator+ (Frame a, Frame b) { return { a.l + b.l, a.r + b.r }; }
inline Frame operator* (Frame a, float g) { return { a.l * g, a.r * g }; }
inline Frame mixFrames (Frame a, Frame b, float t) { return { a.l + (b.l - a.l) * t, a.r + (b.r - a.r) * t }; }
inline float clampf (float v, float lo, float hi) { return std::min (hi, std::max (lo, v)); }
inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }

// Rampa lineal de 10 ms: elimina clics en cualquier cambio.
struct Ramp
{
    float v = 0.0f, step = 1.0f;
    void prepare (double sr, float initial = 0.0f) { step = (float) (1.0 / (0.010 * sr)); v = initial; }
    float next (float target)
    {
        v += clampf (target - v, -step, step);
        return v;
    }
};

struct Ring
{
    std::vector<Frame> buf;
    int w = 0;
    void prepare (int size) { buf.assign ((size_t) std::max (8, size), {}); w = 0; }
    int size() const { return (int) buf.size(); }
    void push (Frame x) { buf[(size_t) w] = x; if (++w >= size()) w = 0; }
    // delay 0 = ultima muestra escrita
    Frame read (double delay) const
    {
        delay = std::min ((double) (size() - 3), std::max (0.0, delay));
        double p = (double) w - 1.0 - delay;
        while (p < 0.0) p += size();
        const int i = (int) p;
        const float f = (float) (p - i);
        return mixFrames (buf[(size_t) (i % size())], buf[(size_t) ((i + 1) % size())], f);
    }
};

struct OnePole
{
    float z = 0.0f;
    float lp (float x, float a) { z += a * (x - z); return z; }
    float hp (float x, float a) { return x - lp (x, a); }
    static float coef (float hz, double sr) { return 1.0f - std::exp (-2.0f * kPi * std::min (hz, (float) sr * 0.45f) / (float) sr); }
};

// Filtro paso bajo resonante (TPT state variable)
struct Svf
{
    float ic1 = 0.0f, ic2 = 0.0f;
    float process (float v0, float g, float k)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = v0 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return v2;
    }
};

// Pitch shifter granular de dos cabezales (suma de ganancias = 1)
struct Shifter
{
    Ring ring;
    double phase = 0.0, window = 2000.0;
    void prepare (double sr, double windowMs)
    {
        window = sr * windowMs * 0.001;
        ring.prepare ((int) (window * 2.0) + 8);
        phase = 0.0;
    }
    Frame process (Frame x, float ratio)
    {
        ring.push (x);
        phase += (1.0 - ratio) / window;
        phase -= std::floor (phase);
        const double p2 = phase + 0.5 - std::floor (phase + 0.5);
        const float s1 = std::sin (kPi * (float) phase), s2 = std::sin (kPi * (float) p2);
        return ring.read (phase * window) * (s1 * s1) + ring.read (p2 * window) * (s2 * s2);
    }
};

struct FxParams
{
    bool on = true;
    float mix = 1.0f;   // 0..1
    int mode = 0;
    float main = 0.0f;  // tiempo en beats, semitonos (Demon) o ms (Doubler)
    float k1 = 0.5f, k2 = 0.5f, levelDb = 0.0f;
};

struct EngineParams
{
    std::array<FxParams, kNumFx> fx {};
    int shape = Linear;
    int solo = -1;
    double bpm = 120.0;
};

struct Position
{
    bool active = false; // false: ninguna region suena
    float pos = 0.0f;    // [0,1) dentro del bucle
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const int longBuf = (int) (sr * 13.0);
        throwRing.prepare (longBuf);
        revRing.prepare (longBuf);
        tapeRing.prepare (longBuf);
        slice.assign ((size_t) (sr * 2.0), {});
        demonShift.prepare (sr, 50.0);
        dblA.prepare (sr, 30.0);
        dblB.prepare (sr, 37.0);
        dblDelayA.prepare ((int) (sr * 0.1));
        dblDelayB.prepare ((int) (sr * 0.1));
        for (int i = 0; i < kNumFx; ++i)
        {
            env[(size_t) i].prepare (sr);
            mixR[(size_t) i].prepare (sr, 1.0f);
            lvlR[(size_t) i].prepare (sr, 1.0f);
            state[(size_t) i] = {};
        }
        soloR.prepare (sr);
        for (auto& f : thLp) f = {};
        for (auto& f : thLp2) f = {};
        for (auto& f : thHp) f = {};
        for (auto& f : thHp2) f = {};
        for (auto& f : revLp) f = {};
        for (auto& f : tapeLp) f = {};
        demonLp[0] = demonLp[1] = {};
        subLp = subLp2 = subEnv = {};
        subSign = 1.0f;
        subPrev = 0.0f;
        delaySmooth = -1.0;
        lfo = 0.0;
        soloIdx = -1;
    }

    Frame process (Frame in, const RegionSet& regions, const EngineParams& p, Position position)
    {
        float target[kNumFx] = {};
        float startOf[kNumFx] = { -1, -1, -1, -1, -1, -1 };

        if (position.active)
            for (int i = 0; i < regions.count; ++i)
            {
                const auto& r = regions.items[(size_t) i];
                if (r.fx < 0 || r.fx >= kNumFx || position.pos < r.start || position.pos >= r.end) continue;
                target[r.fx] = std::max (target[r.fx], regionGain (r, position.pos, p.shape));
                if (startOf[r.fx] < 0.0f || r.start < startOf[r.fx]) startOf[r.fx] = r.start;
            }

        float amt[kNumFx], mx[kNumFx], lv[kNumFx];
        for (int i = 0; i < kNumFx; ++i)
        {
            const auto& f = p.fx[(size_t) i];
            auto& s = state[(size_t) i];
            const bool inside = startOf[i] >= 0.0f;
            if (inside && (! s.inside || startOf[i] != s.start))
            {
                s.t = 0.0;          // entrada en una region nueva
                s.len = 0.0;
                s.phase = 0.0;
                s.delay = 0.0;
            }
            s.inside = inside;
            if (inside) s.start = startOf[i];
            amt[i] = env[(size_t) i].next (f.on ? target[i] : 0.0f);
            mx[i] = mixR[(size_t) i].next (f.mix);
            lv[i] = lvlR[(size_t) i].next (dbToGain (f.levelDb));
        }

        if (p.solo >= 0) soloIdx = p.solo;
        const float solo = soloR.next (p.solo >= 0 ? 1.0f : 0.0f);
        Frame soloSig {};
        const double beat = sr * 60.0 / std::max (40.0, p.bpm);
        lfo += 1.0 / sr;
        if (lfo > 1000.0) lfo -= 1000.0; // todas las LFO usan frecuencias con periodo divisor de 1000 s

        Frame x = in;
        auto insert = [&] (int i, Frame wet)
        {
            const float a = amt[i] * mx[i];
            if (i == soloIdx) soloSig = wet * (lv[i] * a);
            x = mixFrames (x, wet * lv[i], a);
        };

        insert (Tape, tape (x, p.fx[Tape], beat, amt[Tape]));
        insert (Stutter, stutter (x, p.fx[Stutter], beat, amt[Stutter]));
        insert (Reverse, reverse (x, p.fx[Reverse], beat, amt[Reverse]));
        insert (Demon, demon (x, p.fx[Demon]));
        insert (Doubler, doubler (x, p.fx[Doubler]));

        // THROW: envio a delay; las repeticiones siguen sonando fuera de la region
        const Frame echo = throwDelay (x * amt[Throw], p.fx[Throw], beat) * (lv[Throw] * mx[Throw]);
        if (soloIdx == Throw) soloSig = echo;
        x = x + echo;

        for (auto& s : state) s.t += 1.0;
        return mixFrames (x, soloSig, solo);
    }

private:
    struct State
    {
        bool inside = false;
        float start = -1.0f;
        double t = 0.0, len = 0.0, phase = 0.0, delay = 0.0;
    };

    Frame throwDelay (Frame send, const FxParams& f, double beat)
    {
        const double wanted = std::max (1.0, (double) f.main * beat);
        if (delaySmooth < 0.0) delaySmooth = wanted;
        delaySmooth += (wanted - delaySmooth) * (1.0 - std::exp (-1.0 / (0.05 * sr)));

        double wow = 0.0;
        if (f.mode == 0)
            wow = sr * (0.0012 * std::sin (2.0 * 3.141592653589793 * 0.6 * lfo)
                        + 0.00015 * std::sin (2.0 * 3.141592653589793 * 7.0 * lfo));

        Frame d = throwRing.read (delaySmooth - 1.0 + wow);

        float lpHz = 4000.0f, hpHz = 80.0f, drive = 1.4f;
        if (f.mode == 1) { lpHz = 2500.0f;  hpHz = 120.0f; drive = 1.8f; }
        if (f.mode == 2) { lpHz = 20000.0f; hpHz = 10.0f;  drive = 0.0f; }
        if (f.mode == 3) { lpHz = 3400.0f;  hpHz = 300.0f; drive = 1.2f; }
        if (f.mode == 4) { lpHz = 3000.0f;  hpHz = 200.0f; drive = 2.5f; }
        const float al = OnePole::coef (lpHz, sr), ah = OnePole::coef (hpHz, sr);

        auto colour = [&] (float v, int ch)
        {
            v = thHp[ch].hp (thLp[ch].lp (v, al), ah);
            if (f.mode == 3) v = thHp2[ch].hp (thLp2[ch].lp (v, al), ah);
            if (drive > 0.0f) v = std::tanh (v * drive) / drive;
            if (f.mode == 4) v = std::round (v * 64.0f) / 64.0f;
            return v;
        };
        d = { colour (d.l, 0), colour (d.r, 1) };

        const float space = clampf (f.k2, 0.0f, 1.0f);
        const float fb = clampf (f.k1, 0.0f, 1.0f) * 0.92f;
        const float mono = 0.5f * (send.l + send.r);
        // ping-pong segun SPACE
        const Frame write { send.l + (mono - send.l) * space + fb * (d.l + (d.r - d.l) * space),
                            send.r * (1.0f - space)         + fb * (d.r + (d.l - d.r) * space) };
        throwRing.push (write);
        return d;
    }

    Frame reverse (Frame in, const FxParams& f, double beat, float amt)
    {
        revRing.push (in);
        if (amt <= 0.0f) return in;
        auto& s = state[Reverse];
        if (s.len <= 0.0 || s.phase >= s.len)
        {
            s.len = std::max (64.0, std::floor (std::min ((double) f.main * beat, sr * 6.0)));
            s.phase = 0.0;
        }
        Frame wet = revRing.read (2.0 * s.phase + 1.0);
        const double xf = std::max (16.0, std::min (s.len * 0.45, sr * (0.002 + 0.048 * f.k1)));
        wet = wet * (float) std::min (1.0, std::min (s.phase, s.len - s.phase) / xf);
        s.phase += 1.0;

        // TONE: k2 = brillo; DARK y BRIGHT desplazan el corte
        float hz = 800.0f * std::pow (25.0f, clampf (f.k2, 0.0f, 1.0f));
        if (f.mode == 1) hz *= 0.3f;
        if (f.mode == 2) hz *= 3.0f;
        const float a = OnePole::coef (hz, sr);
        return { revLp[0].lp (wet.l, a), revLp[1].lp (wet.r, a) };
    }

    Frame stutter (Frame in, const FxParams& f, double beat, float amt)
    {
        if (amt <= 0.0f) return in;
        auto& s = state[Stutter];
        if (s.len <= 0.0)
            s.len = std::max (64.0, std::floor (std::min ((double) f.main * beat, (double) slice.size() - 1.0)));

        const int len = (int) s.len;
        const long long t = (long long) s.t;
        const long long rep = t / len;
        const int ph = (int) (t % len);
        if (rep == 0) slice[(size_t) ph] = in; // primera pasada: captura

        const float ramp = (f.k2 - 0.5f) * 2.0f; // -1..1 semitonos por repeticion
        const double rate = std::pow (2.0, clampf (ramp * (float) rep, -24.0f, 24.0f) / 12.0);
        double rp = std::fmod ((double) ph * rate, (double) len);
        if (f.mode == 2 && (rep % 2) == 1) rp = (double) len - 1.0 - rp;
        rp = std::max (0.0, std::min (rp, (double) len - 1.0));

        Frame wet = in;
        if (rep > 0)
        {
            const int i = (int) rp;
            wet = mixFrames (slice[(size_t) i], slice[(size_t) std::min (i + 1, len - 1)], (float) (rp - i));
        }

        const double fadeLen = std::max (8.0, std::min (s.len * 0.2, sr * (f.mode == 1 ? 0.012 : 0.003)));
        float g = (float) std::min (1.0, std::min (rp, (double) len - 1.0 - rp) / fadeLen);
        g = std::min (g, (float) std::min (1.0, std::min (ph, len - ph) / fadeLen));
        if (rep == 0) g = (float) std::min (1.0, (double) (len - ph) / fadeLen);
        if (f.mode == 0) g *= (float) clampf ((float) ((0.8 * len - ph) / fadeLen), 0.0f, 1.0f);
        g *= std::pow (1.0f - 0.5f * clampf (f.k1, 0.0f, 1.0f), (float) std::min (rep, 64LL));
        return wet * g;
    }

    Frame tape (Frame in, const FxParams& f, double beat, float amt)
    {
        tapeRing.push (in);
        if (amt <= 0.0f) return in;
        auto& s = state[Tape];
        const double stop = std::max (64.0, (double) f.main * beat);
        const double curve = 0.5 + 2.5 * f.k1; // BRAKE
        double speed = std::max (0.0, 1.0 - s.t / stop);
        if (f.mode == 2 && s.t > stop) speed = std::min (1.0, (s.t - stop) / stop); // SPIN: vuelve a arrancar
        speed = std::pow (speed, curve);
        s.delay += 1.0 - speed;

        const double depth = sr * 0.003 * f.k2 * (f.mode == 1 ? 2.0 : 1.0);
        const double wob = depth * (1.0 + std::sin (2.0 * 3.141592653589793 * 5.0 * lfo));
        Frame wet = tapeRing.read (s.delay + wob);
        const float a = OnePole::coef (f.mode == 1 ? 500.0f + 7000.0f * (float) speed
                                                   : 1500.0f + 18000.0f * (float) speed, sr);
        wet = { tapeLp[0].lp (wet.l, a), tapeLp[1].lp (wet.r, a) };
        return wet * clampf ((float) speed * 8.0f, 0.0f, 1.0f);
    }

    Frame demon (Frame in, const FxParams& f)
    {
        const float ratio = std::pow (2.0f, f.main / 12.0f);
        Frame y = demonShift.process (in, ratio);
        if (std::abs (f.main) < 0.01f) y = in;

        // subarmonico: divisor de octava que sigue la envolvente
        const float low = subLp.lp (0.5f * (y.l + y.r), OnePole::coef (250.0f, sr));
        if (subPrev <= 0.0f && low > 0.0f) subSign = -subSign;
        subPrev = low;
        const float e = subEnv.lp (std::abs (low), OnePole::coef (30.0f, sr));
        const float sub = subLp2.lp (subSign * e, OnePole::coef (180.0f, sr));

        const float growl = clampf (f.k1, 0.0f, 1.0f);
        const float drive = 1.0f + 6.0f * growl;
        float mod = 1.0f;
        if (f.mode == 1) mod = 1.0f - 0.6f * growl * (0.5f + 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 70.0 * lfo));
        if (f.mode == 2) mod = (float) std::sin (2.0 * 3.141592653589793 * 60.0 * lfo);

        const float hz = 12000.0f * std::pow (0.07f, clampf (f.k2, 0.0f, 1.0f)); // DARK
        const float g = std::tan (kPi * std::min (hz, (float) sr * 0.45f) / (float) sr);
        auto shape = [&] (float v, int ch)
        {
            v = std::tanh ((v + sub * growl) * drive) / std::sqrt (drive);
            return demonLp[ch].process (v * mod, g, 0.8f);
        };
        return { shape (y.l, 0), shape (y.r, 1) };
    }

    Frame doubler (Frame in, const FxParams& f)
    {
        const float cents = 25.0f * clampf (f.k1, 0.0f, 1.0f);
        const float spread = clampf (f.k2, 0.0f, 1.0f);
        const float mono = 0.5f * (in.l + in.r);
        const Frame m { mono, mono };

        const float a = dblA.process (m, std::pow (2.0f, cents / 1200.0f)).l;
        const float b = dblB.process (m, std::pow (2.0f, -cents / 1200.0f)).l;
        dblDelayA.push ({ a, a });
        dblDelayB.push ({ b, b });

        float ms = clampf (f.main, 10.0f, 30.0f);
        float msA = ms, msB = ms * 1.35f;
        if (f.mode == 1) { msA *= 0.5f; msB *= 0.5f; }
        if (f.mode == 2)
        {
            msA += 2.5f * (float) std::sin (2.0 * 3.141592653589793 * 0.8 * lfo);
            msB += 2.5f * (float) std::cos (2.0 * 3.141592653589793 * 0.8 * lfo);
        }
        const float va = dblDelayA.read (msA * 0.001 * sr).l;
        const float vb = dblDelayB.read (msB * 0.001 * sr).l;
        const float near = 0.5f + 0.5f * spread, far = 0.5f - 0.5f * spread;
        return { in.l * 0.7f + 0.8f * (va * near + vb * far),
                 in.r * 0.7f + 0.8f * (va * far + vb * near) };
    }

    double sr = 44100.0, delaySmooth = -1.0, lfo = 0.0;
    int soloIdx = -1;
    Ring throwRing, revRing, tapeRing, dblDelayA, dblDelayB;
    std::vector<Frame> slice;
    Shifter demonShift, dblA, dblB;
    std::array<Ramp, kNumFx> env {}, mixR {}, lvlR {};
    std::array<State, kNumFx> state {};
    Ramp soloR;
    OnePole thLp[2], thLp2[2], thHp[2], thHp2[2], revLp[2], tapeLp[2], subLp, subLp2, subEnv;
    Svf demonLp[2];
    float subSign = 1.0f, subPrev = 0.0f;
};
} // namespace vm
