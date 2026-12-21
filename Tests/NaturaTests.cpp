// NATURA — platform-independent DSP unit tests (no framework, no JUCE). Build target: natura_tests.
// NOTE: written and statically reviewed only — not yet compiled or executed (compilation requires approval).
#include "Core/NaturaEngine.h"
#include "Presets/FactoryPresets.h"
#include "DSP/FFT.h"
#include <cstdio>
#include <set>
#include <string>

using namespace natura;

static int failures = 0, checks = 0;
#define CHECK(cond) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

static void testRegistry()
{
    const auto& reg = ParamRegistry::get();
    CHECK (reg.size() == pid::kNumParams);
    std::set<std::string> ids;
    for (int i = 0; i < reg.size(); ++i)
    {
        const auto& d = reg.def (i);
        CHECK (ids.insert (d.id).second);                                  // unique ids
        CHECK (d.defV >= d.minV - 1e-6f && d.defV <= d.maxV + 1e-6f);      // default within range
        if (d.kind == ParamKind::Float && ! d.hidden())
        {
            for (float n : { 0.0f, 0.25f, 0.5f, 0.9f, 1.0f })
            {
                const float v = d.fromNormalised (n);
                CHECK (v >= d.minV - 1e-4f && v <= d.maxV + 1e-4f);
                if (d.step == 0.0f) CHECK (std::abs (d.toNormalised (v) - n) < 2e-3f);   // round trip
            }
        }
    }
    CHECK (reg.indexOf ("s1_wingsize") == pid::phys (0, 0));
    CHECK (reg.indexOf ("fx_space_decay") == pid::fxParam (6, 2));
    CHECK (reg.indexOf ("seq_st16_value") == pid::seqStep (15, 2));
    CHECK (reg.modSourceNames().size() == (size_t) modsrc::Count);
    CHECK (! reg.modDestinations().empty());
}

static void testFactoryPresets()
{
    const auto& reg = ParamRegistry::get();
    std::set<std::string> names;
    for (const auto& p : factoryPresets())
    {
        CHECK (names.insert (p.name).second);   // no duplicates
        CHECK (! p.values.empty());              // no empty placeholders
        for (const auto& [id, v] : p.values)
        {
            const int idx = reg.indexOf (id);
            if (idx < 0) std::printf ("  unknown id in preset '%s': %s\n", p.name, id.c_str());
            CHECK (idx >= 0);
            if (idx >= 0) CHECK (v >= reg.def (idx).minV - 1e-4f && v <= reg.def (idx).maxV + 1e-4f);
        }
    }
}

static void testADSR()
{
    ADSR e; e.prepare (48000.0); e.set (0.01f, 0.05f, 0.5f, 0.1f); e.noteOn();
    float v = 0; for (int i = 0; i < 48000 / 2; ++i) v = e.process();
    CHECK (std::abs (v - 0.5f) < 1e-3f);
    e.noteOff(); for (int i = 0; i < 48000; ++i) v = e.process();
    CHECK (! e.isActive() && v == 0.0f);
}

static void testLFO()
{
    for (int shape = 0; shape < LFO::NumShapes; ++shape)
    {
        LFO l; l.prepare (44100.0, 7); LFO::Settings s; s.shape = shape; s.rateHz = 5.0f; TransportInfo t;
        for (int i = 0; i < 2000; ++i) { const float v = l.advance (32, s, t); CHECK (v >= -1.0001f && v <= 1.0001f); }
    }
}

static void testFilterStability()
{
    dsp::SVF f; f.prepare (48000.0); f.setMode (dsp::SVF::Mode::BandPass);
    Rng r (3); bool finite = true;
    for (int i = 0; i < 200000; ++i) { f.set (20.0f + 20000.0f * r.uniform(), r.uniform()); finite &= std::isfinite (f.process (r.bipolar())); }
    CHECK (finite);
}

static void testFFT()
{
    dsp::FFT fft; fft.prepare (10);
    std::vector<std::complex<float>> x (1024), y;
    Rng r (5); for (auto& v : x) v = { r.bipolar(), 0.0f };
    y = x; fft.perform (y.data(), false); fft.perform (y.data(), true);
    float err = 0; for (size_t i = 0; i < x.size(); ++i) err = std::max (err, std::abs (y[i] / 1024.0f - x[i]));
    CHECK (err < 1e-4f);
}

static void testArpeggiator()
{
    Arpeggiator a; a.prepare (48000.0, 1);
    Arpeggiator::Settings s; s.enabled = true; s.mode = Arpeggiator::Up; s.sync = false; s.rateHz = 10.0f; s.steps = 3;
    a.noteOn (67, 1, false); a.noteOn (60, 1, false); a.noteOn (64, 1, false);
    TransportInfo t; ArpEvent ev[Arpeggiator::kMaxEvents];
    std::vector<int> ons;
    for (int b = 0; b < 100; ++b) { const int n = a.process (480, s, t, ev); for (int i = 0; i < n; ++i) if (ev[i].kind == ArpEvent::Kind::NoteOn) ons.push_back (ev[i].note); }
    CHECK (ons.size() >= 6);
    if (ons.size() >= 6) CHECK (ons[0] == 60 && ons[1] == 64 && ons[2] == 67 && ons[3] == 60);
}

static void testBehaviour()
{
    BehaviourEngine b; b.prepare (48000.0, 0);
    BehaviourEngine::Settings s; s.mode = BehaviourEngine::HoldRelease; s.randomness = 0.0f;
    b.start (1, s);
    for (int i = 0; i < 48000 * 20 / 32; ++i) b.process (32, s);
    CHECK (b.current().stage == 2);               // holds FLIGHT while the note is down
    b.release();
    for (int i = 0; i < 48000 * 20 / 32; ++i) b.process (32, s);
    CHECK (b.current().finished);                 // landed
}

/** Renders every source alone at several sample rates and random block sizes. */
static void testEngineAllSources()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int s = 0; s < kNumSources; ++s)
        {
            NaturaEngine e; e.prepare (sr, 1024);
            float* b = e.snapshot().baseData();
            for (int k = 0; k < kNumSources; ++k) b[pid::src (k, pid::SOn)] = k == s ? 1.0f : 0.0f;
            b[pid::src (s, pid::SBehMode)] = 0;     // continuous, no landing
            for (int fx = 0; fx < kNumEffects; ++fx) b[pid::fx (fx, pid::FxOn)] = 1.0f;   // stress: all effects on
            std::vector<float> l (1024), r (1024);
            Rng rng ((uint32_t) (s + 1));
            MidiEvent on; on.type = MidiEvent::Type::NoteOn; on.number = 60; on.value = 0.9f;
            float peak = 0; bool finite = true; int total = 0; bool sent = false;
            while (total < (int) (sr * 2.0))
            {
                const int n = 1 + rng.integer (1024);
                TransportInfo t; t.isPlaying = true; t.hasPpq = true; t.ppqAtBlockStart = total / sr * 2.0;
                e.process (l.data(), r.data(), n, sent ? nullptr : &on, sent ? 0 : 1, t);
                sent = true;
                for (int i = 0; i < n; ++i) { finite &= std::isfinite (l[(size_t) i]) && std::isfinite (r[(size_t) i]); peak = std::max (peak, std::abs (l[(size_t) i])); }
                total += n;
            }
            if (! finite || peak <= 1e-5f || peak > 1.0f) std::printf ("  source %d @ %.0f Hz: finite=%d peak=%g\n", s, sr, (int) finite, peak);
            CHECK (finite);
            CHECK (peak > 1e-5f);   // produces sound
            CHECK (peak <= 1.0f);   // master limiter
        }
}

int main()
{
    testRegistry();
    testFactoryPresets();
    testADSR();
    testLFO();
    testFilterStability();
    testFFT();
    testArpeggiator();
    testBehaviour();
    testEngineAllSources();
    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
