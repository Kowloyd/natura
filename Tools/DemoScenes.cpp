// NATURA — multi-layer demo scenes (DSP core only). Shows layering, Event Sequencer, mod matrix, Doppler.
#include "Core/NaturaEngine.h"
#include <cstdio>
#include <memory>
#include <string>

using namespace natura;

static void writeWav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return;
    const uint32_t n = (uint32_t) l.size(), data = n * 4;
    auto w32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); }; auto w16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); w32 (36 + data); std::fwrite ("WAVEfmt ", 1, 8, f);
    w32 (16); w16 (1); w16 (2); w32 ((uint32_t) sr); w32 ((uint32_t) sr * 4); w16 (4); w16 (16);
    std::fwrite ("data", 1, 4, f); w32 (data);
    for (uint32_t i = 0; i < n; ++i) for (float v : { l[i], r[i] }) { const int16_t s = (int16_t) std::lround (clamp (v, -1.0f, 1.0f) * 32767.0f); std::fwrite (&s, 2, 1, f); }
    std::fclose (f);
}

struct Note { float t, dur; int note; float vel; };
struct Scene { const char* file; float seconds; double bpm; std::vector<std::pair<std::string, float>> params; std::vector<Note> notes; };

static float destIndex (const std::string& id)
{
    const auto& reg = ParamRegistry::get(); const int idx = reg.indexOf (id);
    const auto& d = reg.modDestinations();
    for (size_t i = 0; i < d.size(); ++i) if (d[i] == idx) return (float) (i + 1);
    std::printf ("no mod dest %s\n", id.c_str()); return 0;
}

int main (int argc, char** argv)
{
    const std::string out = argc > 1 ? argv[1] : ".";
    const int sr = 48000;
    std::vector<Scene> scenes;

    scenes.push_back ({ "25_Forest_Dawn_layered", 26, 90, {
        { "s1_level", 0.35f }, { "s1_beh_mode", 2 }, { "s1_flaprate", 6 }, { "s1_wingsize", 0.4f }, { "s1_pan", -0.4f }, { "s1_spacesend", 0.35f },
        { "s4_on", 1 }, { "s4_wingbeat", 8 }, { "s4_harmonics", 0.1f }, { "s4_stridul", 0.7f }, { "s4_chirprate", 3 }, { "s4_swarm", 0.5f }, { "s4_level", 0.3f }, { "s4_pan", 0.35f }, { "s4_beh_mode", 0 }, { "s4_spacesend", 0.4f },
        { "s5_on", 1 }, { "s5_flow", 0.6f }, { "s5_droprate", 3 }, { "s5_level", 0.3f }, { "s5_beh_mode", 0 }, { "s5_pan", 0.2f },
        { "s6_on", 1 }, { "s6_strength", 0.25f }, { "s6_whistle", 0 }, { "s6_level", 0.4f }, { "s6_beh_mode", 0 }, { "s6_attack", 3 }, { "s6_release", 3 },
        { "fx_space_on", 1 }, { "fx_space_mix", 0.3f }, { "fx_space_size", 0.9f }, { "fx_space_decay", 4 } },
        { { 0.0f, 22.0f, 60, 0.8f }, { 8.0f, 9.0f, 67, 0.7f } } });

    scenes.push_back ({ "26_Foley_Groove_EventSequencer", 17, 100, {
        { "s1_on", 0 },
        { "s5_on", 1 }, { "s5_droprate", 0 }, { "s5_flow", 0 }, { "s5_bubbling", 0 }, { "s5_impact", 0.8f }, { "s5_dropsize", 0.6f }, { "s5_beh_mode", 0 }, { "s5_level", 1.0f }, { "s5_pan", -0.3f },
        { "s7_on", 1 }, { "s7_material", 3 }, { "s7_activity", 0 }, { "s7_breakrate", 0 }, { "s7_force", 0.7f }, { "s7_drag", 0 }, { "s7_beh_mode", 0 }, { "s7_level", 0.9f }, { "s7_pan", 0.3f },
        { "sub_on", 1 }, { "sub_level", 0.28f }, { "sub_wave", 1 }, { "sub_release", 0.15f }, { "sub_output", 0 }, { "sub_fxsend", 0.2f },
        { "seq_on", 1 }, { "seq_mode", 1 }, { "seq_sync", 1 }, { "seq_division", 6 }, { "seq_trigger", 0 }, { "seq_swing", 0.25f }, { "seq_variation", 0.3f },
        { "seq_target1", 0 }, { "seq_target5", 1 }, { "seq_target7", 1 },
        { "seq_st1_active", 1 }, { "seq_st4_active", 1 }, { "seq_st5_active", 0 }, { "seq_st6_active", 1 }, { "seq_st7_active", 1 }, { "seq_st9_active", 1 }, { "seq_st11_active", 1 },
        { "seq_st12_active", 1 }, { "seq_st13_active", 0 }, { "seq_st15_active", 1 }, { "seq_st16_active", 1 },
        { "seq_st4_value", 0.4f }, { "seq_st7_value", 0.5f }, { "seq_st11_value", 0.45f }, { "seq_st16_value", 0.35f }, { "seq_st6_prob", 0.6f }, { "seq_st15_prob", 0.7f },
        { "fx_glitch_on", 1 }, { "fx_glitch_mix", 0.6f }, { "fx_glitch_prob", 0.25f }, { "fx_glitch_division", 9 },
        { "fx_space_on", 1 }, { "fx_space_mix", 0.2f }, { "fx_space_size", 0.4f }, { "fx_space_decay", 1.2f } },
        { { 0.0f, 1.1f, 36, 0.9f }, { 1.2f, 0.5f, 36, 0.7f }, { 2.4f, 1.1f, 39, 0.9f }, { 3.6f, 0.5f, 34, 0.7f }, { 4.8f, 1.1f, 36, 0.9f }, { 6.0f, 0.5f, 36, 0.7f },
          { 7.2f, 1.1f, 41, 0.9f }, { 8.4f, 0.5f, 39, 0.7f }, { 9.6f, 1.1f, 36, 0.9f }, { 10.8f, 0.5f, 36, 0.7f }, { 12.0f, 1.1f, 39, 0.9f }, { 13.2f, 1.5f, 31, 0.9f } } });

    scenes.push_back ({ "27_Storm_Approaching", 26, 90, {
        { "s1_on", 0 },
        { "s6_on", 1 }, { "s6_strength", 0.7f }, { "s6_gustiness", 0.9f }, { "s6_whistle", 0.6f }, { "s6_whistlepitch", 0.35f }, { "s6_pressure", 0.5f }, { "s6_beh_mode", 2 }, { "s6_attack", 5 }, { "s6_release", 4 }, { "s6_level", 0.4f },
        { "s5_on", 1 }, { "s5_droprate", 50 }, { "s5_dropsize", 0.3f }, { "s5_spread", 1 }, { "s5_attack", 8 }, { "s5_release", 4 }, { "s5_beh_mode", 0 }, { "s5_level", 0.35f }, { "s5_spacesend", 0.3f },
        { "s7_on", 1 }, { "s7_material", 1 }, { "s7_activity", 0.2f }, { "s7_breakrate", 0.5f }, { "s7_beh_mode", 0 }, { "s7_level", 0.45f }, { "s7_attack", 6 }, { "s7_spacesend", 0.5f },
        { "fx_subh_on", 1 }, { "fx_subh_intensity", 0.5f }, { "fx_space_on", 1 }, { "fx_space_mix", 0.35f }, { "fx_space_size", 1 }, { "fx_space_decay", 6 } },
        { { 0.0f, 21.0f, 60, 0.85f } } });

    scenes.push_back ({ "28_Creature_Speaks_ModMatrix", 20, 90, {
        { "s1_on", 0 },
        { "s8_on", 1 }, { "s8_frequency", -1 }, { "s8_morph", 0.3f }, { "s8_chaos", 0.6f }, { "s8_drone", 0.8f }, { "s8_breath", 0.4f }, { "s8_resonance", 0.7f },
        { "s8_beh_mode", 2 }, { "s8_attack", 0.3f }, { "s8_release", 1.5f }, { "s8_level", 0.6f }, { "s8_fxsend", 0.8f },
        { "s8_lfo_rate", 0.35f }, { "s8_lfo_depth", 1 }, { "s8_lfo_dest", 7 },
        { "mm1_source", 8 }, { "mm1_dest", destIndex ("s8_morph") }, { "mm1_amount", 0.5f },
        { "mm2_source", 34 }, { "mm2_dest", destIndex ("s8_chaos") }, { "mm2_amount", 0.4f },
        { "mm3_source", 28 }, { "mm3_dest", destIndex ("s8_feedback") }, { "mm3_amount", 0.4f },
        { "fx_fshift_on", 1 }, { "fx_fshift_shift", 60 }, { "fx_fshift_mix", 0.3f },
        { "fx_pitch_on", 1 }, { "fx_pitch_harmony", 0.4f }, { "fx_pitch_interval", -12 }, { "fx_pitch_mix", 0.5f },
        { "fx_smorph_on", 1 }, { "fx_smorph_mix", 0.3f }, { "fx_space_on", 1 }, { "fx_space_mix", 0.3f }, { "fx_space_decay", 4 } },
        { { 0.0f, 2.6f, 48, 0.6f }, { 2.5f, 2.6f, 51, 0.8f }, { 5.0f, 2.6f, 55, 1.0f }, { 7.5f, 2.6f, 53, 0.7f }, { 10.0f, 2.6f, 50, 0.9f }, { 12.5f, 4.0f, 48, 0.6f } } });

    scenes.push_back ({ "29_Swarm_FlyBy_Doppler", 16, 90, {
        { "s1_level", 0.6f }, { "s1_beh_mode", 2 }, { "s1_asym", 0.5f }, { "s1_flaprate", 10 },
        { "s4_on", 1 }, { "s4_swarm", 0.8f }, { "s4_wingbeat", 260 }, { "s4_proximity", 0.9f }, { "s4_wander", 0.6f }, { "s4_level", 1.0f }, { "s4_beh_mode", 0 }, { "master_volume", 4 },
        { "s1_fxsend", 1 }, { "s1_output", 2 }, { "s4_fxsend", 1 }, { "s4_output", 2 },
        { "fx_doppler_on", 1 }, { "fx_doppler_mix", 1 }, { "fx_doppler_trajectory", 0 }, { "fx_doppler_velocity", 22 }, { "fx_doppler_distance", 3 },
        { "fx_space_on", 1 }, { "fx_space_mix", 0.2f }, { "fx_space_size", 0.8f } },
        { { 0.0f, 14.0f, 60, 0.85f } } });

    const auto& reg = ParamRegistry::get();
    for (const auto& sc : scenes)
    {
        auto e = std::make_unique<NaturaEngine>(); e->prepare (sr, 512);
        float* b = e->snapshot().baseData();
        for (int i = 0; i < reg.size(); ++i) b[i] = reg.def (i).defV;
        for (const auto& [id, v] : sc.params) { const int k = reg.indexOf (id); if (k < 0) std::printf ("unknown %s\n", id.c_str()); else b[k] = v; }

        // build sorted event list
        struct Ev { int at; MidiEvent m; };
        std::vector<Ev> evs;
        for (auto& n : sc.notes)
        {
            MidiEvent on; on.type = MidiEvent::Type::NoteOn; on.number = (uint8_t) n.note; on.value = n.vel;
            MidiEvent off = on; off.type = MidiEvent::Type::NoteOff;
            evs.push_back ({ (int) (n.t * sr), on }); evs.push_back ({ (int) ((n.t + n.dur) * sr), off });
        }
        std::sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& c) { return a.at < c.at; });

        const int total = (int) (sc.seconds * sr);
        std::vector<float> L ((size_t) total), R ((size_t) total);
        size_t ei = 0;
        for (int pos = 0; pos < total; pos += 512)
        {
            const int n = std::min (512, total - pos);
            MidiEvent blk[16]; int nb = 0;
            while (ei < evs.size() && evs[ei].at < pos + n && nb < 16) { blk[nb] = evs[ei].m; blk[nb].sampleOffset = std::max (0, evs[ei].at - pos); ++nb; ++ei; }
            TransportInfo t; t.bpm = sc.bpm; t.isPlaying = true; t.hasPpq = true; t.ppqAtBlockStart = pos / (double) sr * sc.bpm / 60.0;
            e->process (L.data() + pos, R.data() + pos, n, blk, nb, t);
        }
        // fade the last 0.5 s
        for (int i = 0; i < sr / 2; ++i) { const float g = (float) i / (sr / 2); L[(size_t) (total - 1 - i)] *= g; R[(size_t) (total - 1 - i)] *= g; }
        float pk = 0; double rms = 0; bool fin = true;
        for (int i = 0; i < total; ++i) { fin &= std::isfinite (L[i]) && std::isfinite (R[i]); pk = std::max (pk, std::max (std::abs (L[i]), std::abs (R[i]))); rms += L[i] * L[i]; }
        std::printf ("%-34s peak %6.1f dB  rms %6.1f dB %s\n", sc.file, 20 * std::log10 (pk + 1e-9), 10 * std::log10 (rms / total + 1e-12), fin ? "" : "NONFINITE");
        writeWav (out + "/" + sc.file + ".wav", L, R, sr);
    }
}
