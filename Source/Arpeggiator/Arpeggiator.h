// NATURA — per-source arpeggiator. Sample-accurate, host-synced, can emit notes or procedural events.
#pragma once
#include "../Core/Common.h"

namespace natura
{
struct ArpEvent
{
    enum class Kind : uint8_t { NoteOn, NoteOff, ProceduralEvent };
    Kind kind = Kind::NoteOn;
    int note = 60;
    float velocity = 1.0f;
    int sampleOffset = 0;
};

class Arpeggiator
{
public:
    enum Mode { Up = 0, Down, UpDown, Random, AsPlayed };
    struct Settings
    {
        bool enabled = false; int mode = Up; float rateHz = 6.0f; bool sync = true; int division = 9;
        float gate = 0.6f; float swing = 0.0f; int octaves = 1; int steps = 8; bool hold = false; bool proceduralTarget = false;
    };
    static constexpr int kMaxNotes = 32;
    static constexpr int kMaxEvents = 64;

    void prepare (double sampleRate, uint32_t seed) noexcept { sr = sampleRate; rng.setSeed (seed); reset(); }
    void reset() noexcept { numHeld = 0; numPhysicallyDown = 0; playingNote = -1; stepCounter = 0; phase = 0.0; needsRestart = true; latched = false; }

    void noteOn (int note, float vel, bool hold) noexcept
    {
        if (hold && latched && numPhysicallyDown == 0) numHeld = 0;   // new chord replaces latched one
        latched = hold;
        ++numPhysicallyDown;
        for (int i = 0; i < numHeld; ++i) if (held[(size_t) i].note == note) return;
        if (numHeld < kMaxNotes) { held[(size_t) numHeld++] = { note, vel, orderCounter++ }; }
        if (numHeld == 1) needsRestart = true;
    }
    void noteOff (int note, bool hold) noexcept
    {
        numPhysicallyDown = std::max (0, numPhysicallyDown - 1);
        if (hold) return;
        removeNote (note);
    }
    void releaseHold() noexcept { if (numPhysicallyDown == 0) numHeld = 0; latched = false; }
    bool hasNotes() const noexcept { return numHeld > 0; }

    /** Generates events for this block into out[]. Returns count. */
    int process (int numSamples, const Settings& s, const TransportInfo& t, ArpEvent* out) noexcept
    {
        int count = 0;
        auto emit = [&] (ArpEvent e) { if (count < kMaxEvents) out[count++] = e; };

        if (! s.hold && latched) { latched = false; if (numPhysicallyDown == 0) numHeld = 0; }

        if (numHeld == 0)
        {
            if (playingNote >= 0) { emit ({ ArpEvent::Kind::NoteOff, playingNote, 0, 0 }); playingNote = -1; }
            needsRestart = true;
            return count;
        }

        const double stepsPerSample = s.sync ? divisionToHz (s.division, t.bpm) / sr : (double) s.rateHz / sr;
        const bool hostLocked = s.sync && t.isPlaying && t.hasPpq;
        if (hostLocked)
        {
            const double beats = kSyncDivisionBeats[(size_t) clamp (s.division, 0, 15)];
            const double hostPhase = t.ppqAtBlockStart / beats;
            if (std::abs (hostPhase - phase) > 0.01 || needsRestart)
            {   // transport jump or (re)start: align to the host grid
                phase = hostPhase;
                stepCounter = (long long) std::ceil (phase - 1.0e-9);
                nextTrigger = triggerTime (stepCounter, s.swing);
                if (needsRestart && phase - std::floor (phase) < 0.02) { stepCounter = (long long) std::floor (phase); nextTrigger = phase; }
                if (needsRestart) patternStep = 0;
                needsRestart = false;
            }
        }
        else if (needsRestart)
        {
            phase = 0.0; stepCounter = 0; nextTrigger = 0.0; patternStep = 0; needsRestart = false;
        }

        for (int i = 0; i < numSamples; ++i)
        {
            if (playingNote >= 0 && phase >= offTime)
            {
                emit ({ ArpEvent::Kind::NoteOff, playingNote, 0, i });
                playingNote = -1;
            }
            if (phase >= nextTrigger)
            {
                const int stepIndex = (int) (patternStep++ % (unsigned) std::max (1, s.steps));
                const int note = noteForStep (stepIndex, s);
                const float vel = velocityForNote (note);
                if (s.proceduralTarget)
                {
                    emit ({ ArpEvent::Kind::ProceduralEvent, note, vel, i });
                }
                else
                {
                    if (playingNote >= 0) emit ({ ArpEvent::Kind::NoteOff, playingNote, 0, i });
                    emit ({ ArpEvent::Kind::NoteOn, note, vel, i });
                    playingNote = note;
                    offTime = nextTrigger + clamp (s.gate, 0.05f, 1.0f) * 0.98;
                }
                ++stepCounter;
                nextTrigger = triggerTime (stepCounter, s.swing);
            }
            phase += stepsPerSample;
        }
        return count;
    }

private:
    struct Held { int note; float vel; unsigned order; };

    static double triggerTime (long long step, float swing) noexcept
    {
        return (double) step + ((step & 1) ? (double) clamp (swing, 0.0f, 0.75f) * 0.5 : 0.0);
    }

    void removeNote (int note) noexcept
    {
        for (int i = 0; i < numHeld; ++i)
            if (held[(size_t) i].note == note)
            {
                for (int j = i; j < numHeld - 1; ++j) held[(size_t) j] = held[(size_t) j + 1];
                --numHeld; return;
            }
    }

    float velocityForNote (int note) const noexcept
    {
        for (int i = 0; i < numHeld; ++i)
        {
            const int d = note - held[(size_t) i].note;
            if (d >= 0 && d % 12 == 0) return held[(size_t) i].vel;   // same pitch class in an upper octave
        }
        return numHeld > 0 ? held[0].vel : 0.8f;
    }

    int noteForStep (int stepIndex, const Settings& s) noexcept
    {
        // Build ordered list (no allocation: fixed arrays).
        std::array<Held, kMaxNotes> sorted {};
        const int n = numHeld;
        for (int i = 0; i < n; ++i) sorted[(size_t) i] = held[(size_t) i];
        if (s.mode == AsPlayed)
            std::sort (sorted.begin(), sorted.begin() + n, [] (const Held& a, const Held& b) { return a.order < b.order; });
        else
            std::sort (sorted.begin(), sorted.begin() + n, [] (const Held& a, const Held& b) { return a.note < b.note; });

        const int oct = clamp (s.octaves, 1, 4);
        const int total = n * oct;
        auto at = [&] (int k) { return sorted[(size_t) (k % n)].note + 12 * (k / n); };

        switch (s.mode)
        {
            case Up:       return clamp (at (stepIndex % total), 0, 127);
            case Down:     return clamp (at (total - 1 - (stepIndex % total)), 0, 127);
            case UpDown:
            {
                if (total == 1) return clamp (at (0), 0, 127);
                const int period = 2 * total - 2;
                const int k = stepIndex % period;
                return clamp (at (k < total ? k : period - k), 0, 127);
            }
            case Random:   return clamp (at (rng.integer (total)), 0, 127);
            case AsPlayed: return clamp (at (stepIndex % total), 0, 127);
            default:       return clamp (at (0), 0, 127);
        }
    }

    double sr = 48000.0;
    Rng rng;
    std::array<Held, kMaxNotes> held {};
    int numHeld = 0, numPhysicallyDown = 0, playingNote = -1;
    unsigned orderCounter = 0, patternStep = 0;
    long long stepCounter = 0;
    double phase = 0.0, nextTrigger = 0.0, offTime = 0.0;
    bool needsRestart = true, latched = false;
};
} // namespace natura
