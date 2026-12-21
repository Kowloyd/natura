#include "FactoryPresets.h"

// Every preset starts from the Init state (Birds & Wings on, everything else off, effects off) and
// overrides only what it needs. Values are in real parameter units; choices / booleans are indices.
// Presets are designed against the implemented engines; levels are to be fine-tuned once listening
// tests are possible (see DEVELOPMENT_STATUS.md — nothing has been compiled yet).

namespace
{
using V = std::vector<std::pair<std::string, float>>;
V birdsOff { { "s1_on", 0 } };
V join (std::initializer_list<V> parts) { V out; for (auto& p : parts) out.insert (out.end(), p.begin(), p.end()); return out; }
V space (float mix, float size, float decay) { return { { "fx_space_on", 1 }, { "fx_space_mix", mix }, { "fx_space_size", size }, { "fx_space_decay", decay } }; }
}

const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> list = {
        // ------------------------------------------------------------- Birds & Wings
        { "Pigeon Takeoff", "Birds & Wings", join ({ { { "s1_wingsize", 0.45f }, { "s1_flaprate", 9 }, { "s1_intensity", 0.9f }, { "s1_feather", 0.7f },
              { "s1_beh_mode", 1 }, { "s1_beh_sequence", 0 }, { "s1_release", 0.4f }, { "s1_spacesend", 0.2f } }, space (0.25f, 0.5f, 1.8f) }) },
        { "Raptor Glide", "Birds & Wings", join ({ { { "s1_wingsize", 0.92f }, { "s1_flaprate", 2.4f }, { "s1_flex", 0.75f }, { "s1_intensity", 0.5f },
              { "s1_aero", 0.75f }, { "s1_speed", 0.8f }, { "s1_beh_mode", 3 }, { "s1_beh_intensity", 0.35f }, { "s1_body", 0.6f } }, space (0.2f, 0.8f, 3.5f) }) },
        { "Hummingbird Hover", "Birds & Wings", { { "s1_wingsize", 0.04f }, { "s1_flaprate", 30 }, { "s1_flex", 0.2f }, { "s1_feather", 0.3f },
              { "s1_body", 0.25f }, { "s1_aero", 0.2f }, { "s1_beh_mode", 0 }, { "s1_modamount", 0.4f }, { "s1_modrate", 3 } } },
        { "Flock Fly-By", "Birds & Wings", join ({ { { "s1_wingsize", 0.35f }, { "s1_flaprate", 11 }, { "s1_asym", 0.6f }, { "s1_beh_mode", 2 },
              { "fx_doppler_on", 1 }, { "fx_doppler_mix", 1 }, { "fx_doppler_velocity", 18 }, { "fx_doppler_distance", 6 } }, space (0.2f, 0.7f, 2.5f) }) },

        // ------------------------------------------------------------- Animals
        { "Horse Gallop Dirt", "Animals", join ({ birdsOff, { { "s2_level", 0.32f }, { "s2_on", 1 }, { "s2_mass", 0.8f }, { "s2_mspeed", 0.85f }, { "s2_stepfreq", 1.6f },
              { "s2_surface", 0 }, { "s2_impact", 0.8f }, { "s2_footsize", 0.6f }, { "s2_bodymove", 0.5f }, { "s2_beh_mode", 0 } } }) },
        { "Dog Trot Gravel", "Animals", join ({ birdsOff, { { "s2_level", 1.0f }, { "s2_on", 1 }, { "s2_mass", 0.3f }, { "s2_mspeed", 0.55f }, { "s2_stepfreq", 2.4f },
              { "s2_surface", 2 }, { "s2_impact", 0.55f }, { "s2_footsize", 0.3f }, { "s2_irregular", 0.3f }, { "s2_beh_mode", 0 } } }) },
        { "Cat Steps on Wood", "Animals", join ({ birdsOff, { { "s2_on", 1 }, { "s2_mass", 0.1f }, { "s2_mspeed", 0.3f }, { "s2_stepfreq", 1.4f },
              { "s2_surface", 5 }, { "s2_impact", 0.3f }, { "s2_footsize", 0.15f }, { "s2_friction", 0.1f }, { "s2_beh_mode", 0 } } }) },
        { "Heavy Beast in Mud", "Animals", join ({ birdsOff, { { "s2_on", 1 }, { "s2_mass", 1.0f }, { "s2_mspeed", 0.32f }, { "s2_stepfreq", 0.9f },
              { "s2_surface", 4 }, { "s2_impact", 0.9f }, { "s2_footsize", 0.9f }, { "s2_frequency", -0.8f }, { "s2_beh_mode", 2 } } }) },

        // ------------------------------------------------------------- Human Foley
        { "Boots on Concrete", "Human Foley", join ({ birdsOff, { { "s3_on", 1 }, { "s3_pace", 1.8f }, { "s3_weight", 0.7f }, { "s3_shoe", 0.85f },
              { "s3_surface", 0 }, { "s3_cloth", 0.35f }, { "s3_breath", 0.0f }, { "s3_beh_mode", 0 } }, space (0.15f, 0.4f, 1.2f) }) },
        { "Sneakers in Snow", "Human Foley", join ({ birdsOff, { { "s3_on", 1 }, { "s3_pace", 1.6f }, { "s3_shoe", 0.2f }, { "s3_surface", 6 },
              { "s3_cloth", 0.5f }, { "s3_breath", 0.25f }, { "s3_beh_mode", 0 } } }) },
        { "Runner on Gravel", "Human Foley", join ({ birdsOff, { { "s3_level", 0.45f }, { "s3_on", 1 }, { "s3_pace", 2.6f }, { "s3_exertion", 0.85f }, { "s3_surface", 2 },
              { "s3_breath", 0.6f }, { "s3_cloth", 0.55f }, { "s3_beh_mode", 3 } } }) },
        { "Heels on Tile", "Human Foley", join ({ birdsOff, { { "s3_on", 1 }, { "s3_pace", 1.9f }, { "s3_weight", 0.35f }, { "s3_shoe", 1.0f },
              { "s3_surface", 5 }, { "s3_cloth", 0.15f }, { "s3_beh_mode", 0 } }, space (0.3f, 0.6f, 2.2f) }) },

        // ------------------------------------------------------------- Insects
        { "Summer Bee", "Insects", join ({ birdsOff, { { "s4_on", 1 }, { "s4_wingbeat", 230 }, { "s4_bodysize", 0.55f }, { "s4_harmonics", 0.65f },
              { "s4_proximity", 0.7f }, { "s4_wander", 0.5f }, { "s4_beh_mode", 2 } } }) },
        { "Mosquito Close", "Insects", join ({ birdsOff, { { "s4_on", 1 }, { "s4_wingbeat", 600 }, { "s4_bodysize", 0.1f }, { "s4_harmonics", 0.8f },
              { "s4_proximity", 0.95f }, { "s4_wander", 0.7f }, { "s4_flutter", 0.4f }, { "s4_beh_mode", 2 } } }) },
        { "Night Crickets", "Insects", join ({ birdsOff, { { "s4_on", 1 }, { "s4_wingbeat", 8 }, { "s4_harmonics", 0.1f }, { "s4_stridul", 0.9f },
              { "s4_chirprate", 3.5f }, { "s4_swarm", 0.6f }, { "s4_beh_mode", 0 }, { "s4_level", 0.6f } }, space (0.25f, 0.9f, 4.0f) }) },
        { "Butterfly Garden", "Insects", join ({ birdsOff, { { "s4_on", 1 }, { "s4_wingbeat", 9 }, { "s4_bodysize", 0.8f }, { "s4_flutter", 0.7f },
              { "s4_proximity", 0.8f }, { "s4_beh_mode", 0 } } }) },
        { "Fly Swarm", "Insects", join ({ birdsOff, { { "s4_on", 1 }, { "s4_wingbeat", 190 }, { "s4_swarm", 1.0f }, { "s4_wander", 0.8f },
              { "s4_proximity", 0.5f }, { "s4_texture", 0.3f }, { "s4_beh_mode", 2 } } }) },

        // ------------------------------------------------------------- Water
        { "Rain on Pond", "Water", join ({ birdsOff, { { "s5_on", 1 }, { "s5_droprate", 45 }, { "s5_dropsize", 0.35f }, { "s5_impact", 0.5f },
              { "s5_spread", 0.9f }, { "s5_beh_mode", 0 } }, space (0.2f, 0.8f, 2.0f) }) },
        { "Mountain Stream", "Water", join ({ birdsOff, { { "s5_on", 1 }, { "s5_droprate", 8 }, { "s5_flow", 0.85f }, { "s5_turbulence", 0.6f },
              { "s5_bubbling", 0.3f }, { "s5_beh_mode", 0 } } }) },
        { "Underwater Bubbles", "Water", join ({ birdsOff, { { "s5_level", 0.3f }, { "s5_on", 1 }, { "s5_droprate", 0 }, { "s5_bubbling", 0.8f }, { "s5_underwater", 0.85f },
              { "s5_flow", 0.2f }, { "s5_beh_mode", 0 } } }) },
        { "Cave Drips", "Water", join ({ birdsOff, { { "s5_on", 1 }, { "s5_droprate", 1.5f }, { "s5_dropsize", 0.6f }, { "s5_viscosity", 0.1f },
              { "s5_impact", 0.7f }, { "s5_beh_mode", 0 }, { "s5_spacesend", 0.6f } }, space (0.5f, 1.0f, 6.0f) }) },
        { "Boiling Pot", "Water", join ({ birdsOff, { { "s5_on", 1 }, { "s5_droprate", 0 }, { "s5_bubbling", 1.0f }, { "s5_turbulence", 0.9f },
              { "s5_viscosity", 0.5f }, { "s5_flow", 0.4f }, { "s5_beh_mode", 0 } } }) },

        // ------------------------------------------------------------- Wind
        { "Winter Storm Howl", "Wind", join ({ birdsOff, { { "s6_level", 0.4f }, { "s6_on", 1 }, { "s6_strength", 0.85f }, { "s6_gustiness", 0.8f }, { "s6_whistle", 0.7f },
              { "s6_whistlepitch", 0.45f }, { "s6_focus", 0.7f }, { "s6_pressure", 0.6f }, { "s6_beh_mode", 2 }, { "s6_attack", 1.5f }, { "s6_release", 4 } } }) },
        { "Gentle Breeze", "Wind", join ({ birdsOff, { { "s6_on", 1 }, { "s6_strength", 0.3f }, { "s6_gustiness", 0.3f }, { "s6_whistle", 0.0f },
              { "s6_airflow", 0.7f }, { "s6_beh_mode", 0 }, { "s6_attack", 2 }, { "s6_release", 3 } } }) },
        { "Desert Gusts", "Wind", join ({ birdsOff, { { "s6_on", 1 }, { "s6_strength", 0.6f }, { "s6_gustiness", 1.0f }, { "s6_gustrate", 0.5f },
              { "s6_airflow", 0.9f }, { "s6_whistle", 0.2f }, { "s6_beh_mode", 2 }, { "s6_attack", 1 }, { "s6_release", 3 } } }) },

        // ------------------------------------------------------------- Earth & Vegetation
        { "Forest Floor Leaves", "Earth & Vegetation", join ({ birdsOff, { { "s7_on", 1 }, { "s7_material", 0 }, { "s7_activity", 0.55f },
              { "s7_crunch", 0.6f }, { "s7_moisture", 0.1f }, { "s7_beh_mode", 3 } } }) },
        { "Branch Snap", "Earth & Vegetation", join ({ birdsOff, { { "s7_level", 0.6f }, { "s7_on", 1 }, { "s7_material", 1 }, { "s7_activity", 0.15f }, { "s7_force", 0.9f },
              { "s7_hardness", 0.7f }, { "s7_breakrate", 0.0f }, { "s7_beh_mode", 1 } }, space (0.2f, 0.7f, 2.0f) }) },
        { "Gravel Path", "Earth & Vegetation", join ({ birdsOff, { { "s7_on", 1 }, { "s7_material", 5 }, { "s7_activity", 0.6f }, { "s7_crunch", 0.8f },
              { "s7_drag", 0.2f }, { "s7_beh_mode", 0 } } }) },
        { "Ice Lake Cracks", "Earth & Vegetation", join ({ birdsOff, { { "s7_level", 0.4f }, { "s7_on", 1 }, { "s7_material", 7 }, { "s7_activity", 0.2f }, { "s7_breakrate", 0.45f },
              { "s7_hardness", 0.9f }, { "s7_beh_mode", 0 }, { "s7_spacesend", 0.5f } }, space (0.45f, 1.0f, 7.0f) }) },

        // ------------------------------------------------------------- Organic Textures
        { "Living Membrane", "Organic Textures", join ({ birdsOff, { { "s8_on", 1 }, { "s8_complexity", 0.7f }, { "s8_chaos", 0.5f }, { "s8_texture", 0.6f },
              { "s8_drone", 0.4f }, { "s8_breath", 0.5f }, { "s8_beh_mode", 2 } } }) },
        { "Alien Throat", "Organic Textures", join ({ birdsOff, { { "s8_on", 1 }, { "s8_morph", 0.2f }, { "s8_feedback", 0.6f }, { "s8_harmonicity", 0.6f },
              { "s8_resonance", 0.8f }, { "s8_frequency", -1.5f }, { "s8_beh_mode", 3 } } }) },

        // ------------------------------------------------------------- Cinematic Drones
        { "Abyssal Organism", "Cinematic Drones", join ({ birdsOff, { { "s8_on", 1 }, { "s8_drone", 0.9f }, { "s8_growth", 0.15f }, { "s8_harmonicity", 0.4f },
              { "s8_frequency", -2 }, { "s8_attack", 3 }, { "s8_release", 8 }, { "s8_fxsend", 0.8f }, { "s8_spacesend", 0.5f }, { "s8_beh_mode", 2 },
              { "fx_smorph_on", 1 }, { "fx_smorph_mix", 0.5f }, { "fx_smorph_smear", 0.9f }, { "fx_subh_on", 1 }, { "fx_subh_intensity", 0.4f } },
              space (0.6f, 1.0f, 12.0f) }) },
        { "Wind Cathedral", "Cinematic Drones", join ({ birdsOff, { { "s6_on", 1 }, { "s6_strength", 0.6f }, { "s6_whistle", 0.8f }, { "s6_focus", 0.9f },
              { "s6_attack", 3 }, { "s6_release", 6 }, { "s6_fxsend", 0.9f }, { "s6_beh_mode", 2 },
              { "fx_reso_on", 1 }, { "fx_reso_material", 2 }, { "fx_reso_freq", 196 }, { "fx_reso_decay", 5 }, { "fx_reso_mix", 0.45f } },
              space (0.55f, 1.0f, 9.0f) }) },

        // ------------------------------------------------------------- Cinematic Impacts
        { "Earth Fracture Hit", "Cinematic Impacts", join ({ birdsOff, { { "s7_level", 0.5f }, { "s7_on", 1 }, { "s7_material", 1 }, { "s7_force", 1.0f }, { "s7_activity", 0.3f },
              { "s7_frequency", -1 }, { "s7_beh_mode", 1 }, { "s7_fxsend", 1 },
              { "fx_subh_on", 1 }, { "fx_subh_intensity", 0.8f }, { "fx_subh_enhance", 0.6f },
              { "fx_reso_on", 1 }, { "fx_reso_material", 1 }, { "fx_reso_freq", 70 }, { "fx_reso_mix", 0.35f } }, space (0.4f, 0.9f, 5.0f) }) },
        { "Water Slam", "Cinematic Impacts", join ({ birdsOff, { { "s5_level", 0.5f }, { "s5_on", 1 }, { "s5_splash", 1.0f }, { "s5_droprate", 0 }, { "s5_dropsize", 0.9f },
              { "s5_frequency", -1.2f }, { "s5_fxsend", 1 }, { "s5_beh_mode", 1 },
              { "fx_subh_on", 1 }, { "fx_subh_intensity", 0.7f } }, space (0.35f, 0.8f, 4.0f) }) },

        // ------------------------------------------------------------- Sci-Fi
        { "Insectoid Machine", "Sci-Fi", join ({ birdsOff, { { "s4_level", 0.5f }, { "s4_on", 1 }, { "s4_wingbeat", 120 }, { "s4_harmonics", 0.9f }, { "s4_stridul", 0.4f },
              { "s4_fxsend", 1 }, { "s4_beh_mode", 2 },
              { "fx_fshift_on", 1 }, { "fx_fshift_shift", 140 }, { "fx_fshift_moddepth", 80 }, { "fx_fshift_mix", 0.6f },
              { "fx_glitch_on", 1 }, { "fx_glitch_prob", 0.35f }, { "fx_glitch_mix", 0.7f } } }) },
        { "Plasma Wings", "Sci-Fi", join ({ { { "s1_wingsize", 0.6f }, { "s1_flaprate", 5 }, { "s1_fxsend", 1 }, { "s1_beh_mode", 2 },
              { "fx_pitch_on", 1 }, { "fx_pitch_shift", 7 }, { "fx_pitch_harmony", 0.5f }, { "fx_pitch_interval", 12 }, { "fx_pitch_mix", 0.6f },
              { "fx_fshift_on", 1 }, { "fx_fshift_shift", -220 }, { "fx_fshift_mix", 0.5f } }, space (0.35f, 0.8f, 3.5f) }) },

        // ------------------------------------------------------------- Horror
        { "Swarm in the Walls", "Horror", join ({ birdsOff, { { "s4_on", 1 }, { "s4_swarm", 1 }, { "s4_proximity", 0.3f }, { "s4_wingbeat", 160 },
              { "s4_texture", 0.7f }, { "s4_fxsend", 1 }, { "s4_beh_mode", 2 },
              { "fx_sdist_on", 1 }, { "fx_sdist_destroy", 0.45f }, { "fx_sdist_mix", 0.6f } }, space (0.5f, 0.6f, 3.0f) }) },
        { "Breathing Darkness", "Horror", join ({ birdsOff, { { "s3_on", 1 }, { "s3_steps", 0 }, { "s3_cloth", 0.2f }, { "s3_breath", 1 },
              { "s3_exertion", 0.4f }, { "s3_fxsend", 1 }, { "s3_beh_mode", 0 },
              { "fx_pitch_on", 1 }, { "fx_pitch_shift", -9 }, { "fx_pitch_mix", 0.8f } }, space (0.55f, 0.9f, 6.0f) }) },

        // ------------------------------------------------------------- Experimental
        { "Granular Rainforest", "Experimental", join ({ { { "s1_level", 0.45f }, { "s1_beh_mode", 2 }, { "s4_on", 1 }, { "s4_stridul", 0.6f }, { "s4_level", 0.4f },
              { "s5_on", 1 }, { "s5_droprate", 20 }, { "s5_level", 0.5f },
              { "fx_gran_on", 1 }, { "fx_gran_mix", 0.4f }, { "fx_gran_density", 40 }, { "fx_gran_random", 0.7f } }, space (0.3f, 0.9f, 3.5f) }) },
        { "Time-Warped Steps", "Experimental", join ({ birdsOff, { { "s3_on", 1 }, { "s3_surface", 1 }, { "s3_fxsend", 1 }, { "s3_beh_mode", 0 },
              { "fx_twarp_on", 1 }, { "fx_twarp_stretch", 3 }, { "fx_twarp_mix", 0.7f }, { "fx_twarp_scatter", 0.3f } } }) },

        // ------------------------------------------------------------- Hybrid Sound Design
        { "Hybrid Grain Bed (load a sample)", "Hybrid Sound Design", join ({ birdsOff, { { "s8_on", 1 }, { "s8_drone", 0.5f }, { "smp_on", 1 }, { "smp_mode", 1 },
              { "hybrid_blend", 0.5f }, { "smp_gdensity", 35 }, { "smp_gspray", 0.4f } }, space (0.4f, 0.9f, 5.0f) }) },
        { "Resonant Rain Hybrid", "Hybrid Sound Design", join ({ birdsOff, { { "s5_on", 1 }, { "s5_droprate", 25 }, { "s5_fxsend", 0.8f },
              { "smp_on", 1 }, { "hybrid_blend", 0.35f },
              { "fx_reso_on", 1 }, { "fx_reso_material", 3 }, { "fx_reso_freq", 330 }, { "fx_reso_mix", 0.5f } }, space (0.3f, 0.7f, 3.0f) }) },
    };
    return list;
}
