// NATURA — offline demo renderer (DSP core only, no JUCE). Renders factory presets to WAV.
#include "Core/NaturaEngine.h"
#include "Presets/FactoryPresets.h"
#include <cstdio>
#include <memory>
#include <string>

using namespace natura;

static void writeWav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) return;
    const uint32_t n = (uint32_t) l.size(), data = n * 4;
    auto w32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto w16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); w32 (36 + data); std::fwrite ("WAVEfmt ", 1, 8, f);
    w32 (16); w16 (1); w16 (2); w32 ((uint32_t) sr); w32 ((uint32_t) sr * 4); w16 (4); w16 (16);
    std::fwrite ("data", 1, 4, f); w32 (data);
    for (uint32_t i = 0; i < n; ++i)
        for (float v : { l[i], r[i] }) { const int16_t s = (int16_t) std::lround (clamp (v, -1.0f, 1.0f) * 32767.0f); std::fwrite (&s, 2, 1, f); }
    std::fclose (f);
}

int main (int argc, char** argv)
{
    const std::string outDir = argc > 1 ? argv[1] : ".";
    const int sr = 48000;
    struct Scene { const char* preset; float hold; float total; int note; };
    const Scene scenes[] = {
        { "Pigeon Takeoff", 4.0f, 6.5f, 60 },    { "Raptor Glide", 6.0f, 10.0f, 55 },   { "Hummingbird Hover", 4.0f, 5.0f, 60 },
        { "Horse Gallop Dirt", 6.0f, 7.0f, 60 }, { "Dog Trot Gravel", 5.0f, 6.0f, 60 }, { "Boots on Concrete", 6.0f, 7.0f, 60 },
        { "Runner on Gravel", 6.0f, 8.0f, 60 },  { "Summer Bee", 6.0f, 7.0f, 60 },      { "Night Crickets", 7.0f, 9.0f, 60 },
        { "Rain on Pond", 7.0f, 8.5f, 60 },      { "Mountain Stream", 7.0f, 8.5f, 60 }, { "Underwater Bubbles", 6.0f, 7.5f, 60 },
        { "Winter Storm Howl", 8.0f, 11.0f, 60 },{ "Forest Floor Leaves", 6.0f, 7.0f, 60 }, { "Branch Snap", 0.3f, 4.0f, 60 },
        { "Ice Lake Cracks", 8.0f, 11.0f, 60 },  { "Living Membrane", 7.0f, 8.5f, 48 },  { "Alien Throat", 6.0f, 7.5f, 43 },
        { "Abyssal Organism", 8.0f, 14.0f, 36 }, { "Earth Fracture Hit", 0.3f, 6.0f, 48 }, { "Water Slam", 0.3f, 5.0f, 48 },
        { "Insectoid Machine", 6.0f, 7.5f, 60 }, { "Swarm in the Walls", 7.0f, 9.0f, 60 }, { "Granular Rainforest", 8.0f, 10.0f, 60 },
    };
    const auto& reg = ParamRegistry::get();
    if (argc > 2 && std::string (argv[2]) == "cal")
    {   // level calibration: each source alone, default parameters, behaviour off, no effects
        for (int s = 0; s < kNumSources; ++s)
        {
            auto e = std::make_unique<NaturaEngine>(); e->prepare (sr, 512);
            float* b = e->snapshot().baseData();
            for (int i = 0; i < reg.size(); ++i) b[i] = reg.def (i).defV;
            for (int k = 0; k < kNumSources; ++k) b[pid::src (k, pid::SOn)] = k == s ? 1.0f : 0.0f;
            b[pid::src (s, pid::SBehMode)] = 0;
            b[pid::global (pid::CinematicLevel)] = 0;
            const int total = 6 * sr; std::vector<float> L ((size_t) total), R ((size_t) total);
            MidiEvent on; on.type = MidiEvent::Type::NoteOn; on.number = 60; on.value = 0.85f;
            for (int pos = 0; pos < total; pos += 512) { TransportInfo t; e->process (L.data() + pos, R.data() + pos, std::min (512, total - pos), pos == 0 ? &on : nullptr, pos == 0 ? 1 : 0, t); }
            double rms = 0; float pk = 0; for (int i = sr; i < total; ++i) { rms += L[i] * L[i]; pk = std::max (pk, std::abs (L[i])); }
            std::printf ("source %d %-20s rms %6.1f dB peak %6.1f dB\n", s, kSourceInfo[s].title, 10 * std::log10 (rms / (total - sr) + 1e-12), 20 * std::log10 (pk + 1e-9));
        }
        return 0;
    }
    int idx = 0;
    for (const auto& sc : scenes)
    {
        const FactoryPreset* fp = nullptr;
        for (const auto& p : factoryPresets()) if (std::string (p.name) == sc.preset) fp = &p;
        if (! fp) { std::printf ("missing preset %s\n", sc.preset); continue; }
        auto e = std::make_unique<NaturaEngine>();
        e->prepare (sr, 512);
        float* b = e->snapshot().baseData();
        for (int i = 0; i < reg.size(); ++i) b[i] = reg.def (i).defV;
        for (const auto& [id, v] : fp->values) { const int k = reg.indexOf (id); if (k >= 0) b[k] = v; }

        const int total = (int) (sc.total * sr), offAt = (int) (sc.hold * sr);
        std::vector<float> L ((size_t) total), R ((size_t) total);
        int pos = 0; bool on = false, off = false;
        while (pos < total)
        {
            const int n = std::min (512, total - pos);
            MidiEvent ev[1]; int ne = 0;
            if (! on) { ev[0].type = MidiEvent::Type::NoteOn; ev[0].number = (uint8_t) sc.note; ev[0].value = 0.85f; ev[0].sampleOffset = 0; ne = 1; on = true; }
            else if (! off && pos + n > offAt) { ev[0].type = MidiEvent::Type::NoteOff; ev[0].number = (uint8_t) sc.note; ev[0].sampleOffset = offAt - pos; ne = 1; off = true; }
            TransportInfo t; t.bpm = 120; t.isPlaying = true; t.hasPpq = true; t.ppqAtBlockStart = pos / (double) sr * 2.0;
            e->process (L.data() + pos, R.data() + pos, n, ev, ne, t);
            pos += n;
        }
        float peak = 0; double rms = 0; bool finite = true;
        for (int i = 0; i < total; ++i) { finite &= std::isfinite (L[i]) && std::isfinite (R[i]); peak = std::max (peak, std::max (std::abs (L[i]), std::abs (R[i]))); rms += L[i] * L[i]; }
        rms = std::sqrt (rms / total);
        std::printf ("%-24s peak %6.1f dB  rms %6.1f dB  %s\n", sc.preset, 20 * std::log10 (peak + 1e-9), 20 * std::log10 (rms + 1e-9), finite ? "" : "NON-FINITE");
        char name[256]; std::snprintf (name, sizeof name, "%s/%02d_%s.wav", outDir.c_str(), ++idx, sc.preset);
        for (char* c = name + outDir.size() + 1; *c; ++c) if (*c == ' ') *c = '_';
        writeWav (name, L, R, sr);
    }
}
