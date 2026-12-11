// =====================================================================
// Audio.h  -  small sound system (Windows, no extra files needed)
//   * every sound effect is generated in code (noise, sine waves, envelopes)
//   * a mixer thread plays several sounds at the same time through winmm
// =====================================================================
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

typedef std::vector<short> Sound;

namespace Sfx
{
    const int   kRate = 22050;
    const float kPi   = 3.14159265f;

    static float Rand01() { return std::rand() / (float)RAND_MAX; }
    static float Noise()  { return Rand01() * 2.0f - 1.0f; }

    static Sound Make(float seconds) { return Sound((size_t)(seconds * kRate), 0); }
    static short Pcm(float v) { return (short)(std::fmax(-1.0f, std::fmin(1.0f, v)) * 30000.0f); }

    // a footstep of a shoe on a wooden floor: a tiny heel click, a hollow "tok" and the low boom of the boards under it
    static Sound Step(float pitch)
    {
        Sound s = Make(0.20f);
        float lp = 0.0f, lp2 = 0.0f, phase = 0.0f;
        for (size_t i = 0; i < s.size(); i++)
        {
            float t = i / (float)kRate;
            lp  += (Noise() - lp)  * 0.55f;                       // band-passed noise = the click of the heel
            lp2 += (lp - lp2)      * 0.25f;
            float click = (lp - lp2) * std::exp(-t * 420.0f) * 1.3f;
            phase += 2.0f * kPi * (185.0f * pitch) * (1.0f - 1.2f * t) / kRate;     // the "tok" sinks a little in pitch
            float tok  = std::sin(phase) * std::exp(-t * 38.0f);
            float tok2 = std::sin(2.0f * phase * 1.5f) * std::exp(-t * 75.0f) * 0.35f;  // wooden overtone
            float boom = std::sin(2.0f * kPi * 78.0f * pitch * t) * std::exp(-t * 22.0f) * 0.45f; // the boards underneath
            s[i] = Pcm(0.65f * (click + tok + tok2 + boom));
        }
        return s;
    }

    // horror switched on: a falling, out-of-tune scream over a deep rumble that swells and fades
    static Sound HorrorOn()
    {
        Sound s = Make(3.0f);
        float phA = 0.0f, phB = 0.0f, lp = 0.0f;
        for (size_t i = 0; i < s.size(); i++)
        {
            float t = i / (float)kRate;
            float f = 700.0f * std::exp(-t * 0.9f) + 90.0f;          // sweeps down
            phA += 2.0f * kPi * f / kRate;
            phB += 2.0f * kPi * f * 1.414f / kRate;                   // a tritone above: uneasy
            float saw = std::fmod(phA, 2.0f * kPi) / kPi - 1.0f;
            float scream = (0.5f * saw + 0.35f * std::sin(phB)) * (0.75f + 0.25f * std::sin(2.0f * kPi * 7.0f * t));
            float env = (t < 0.04f ? t / 0.04f : 1.0f) * std::exp(-t * 0.9f);
            lp += (Noise() - lp) * 0.04f;
            float rumble = lp * 5.0f * std::sin(kPi * std::fmin(1.0f, t / 3.0f));
            s[i] = Pcm(0.40f * scream * env + 0.45f * rumble);
        }
        return s;
    }

    // a heartbeat: "lub-dub"
    static Sound Heartbeat()
    {
        Sound s = Make(0.55f);
        for (size_t i = 0; i < s.size(); i++)
        {
            float t = i / (float)kRate, t2 = t - 0.24f;
            float a = std::sin(2.0f * kPi * 55.0f * t) * std::exp(-t * 22.0f);
            float b = t2 > 0.0f ? 0.7f * std::sin(2.0f * kPi * 48.0f * t2) * std::exp(-t2 * 26.0f) : 0.0f;
            s[i] = Pcm(0.9f * (a + b));
        }
        return s;
    }

    // a creak of old wood / a ghostly whisper: band-passed noise that wobbles up and down
    static Sound Creak(float baseHz)
    {
        Sound s = Make(1.6f);
        float lp = 0.0f, lp2 = 0.0f;
        for (size_t i = 0; i < s.size(); i++)
        {
            float t = i / (float)kRate;
            float f = baseHz * (1.0f + 0.5f * std::sin(2.0f * kPi * 1.3f * t) + 0.3f * std::sin(2.0f * kPi * 4.1f * t));
            float a = 2.0f * kPi * f / kRate;
            lp  += (Noise() - lp) * a;
            lp2 += (lp - lp2) * a;
            float band = (lp - lp2) * 9.0f;
            float env = std::sin(kPi * t / 1.6f);
            s[i] = Pcm(0.55f * band * env * env);
        }
        return s;
    }

    // an object starts its interaction: a short rising whoosh
    static Sound Whoosh()
    {
        Sound s = Make(0.7f);
        float lp = 0.0f;
        for (size_t i = 0; i < s.size(); i++)
        {
            float t = i / (float)kRate;
            float a = std::sin(kPi * t / 0.7f);                       // fades in and out
            lp += (Noise() - lp) * (0.05f + 0.25f * t);               // the noise gets brighter as it rises
            s[i] = Pcm(0.5f * a * a * lp * 3.0f);
        }
        return s;
    }

    // a wall switch: a crisp mechanical click
    static Sound Click()
    {
        Sound s = Make(0.12f);
        for (size_t i = 0; i < s.size(); i++)
        {
            float t = i / (float)kRate, t2 = t - 0.05f;
            float a = Noise() * std::exp(-t * 300.0f);
            float b = t2 > 0.0f ? Noise() * std::exp(-t2 * 260.0f) * 0.7f : 0.0f;
            s[i] = Pcm(0.6f * (a + b) + 0.25f * std::sin(2.0f * kPi * 1500.0f * t) * std::exp(-t * 120.0f));
        }
        return s;
    }

    // the player bumps into a wall: a dull low thud
    static Sound Thud()
    {
        Sound s = Make(0.3f);
        float phase = 0.0f;
        for (size_t i = 0; i < s.size(); i++)
        {
            float t = i / (float)kRate;
            phase += 2.0f * kPi * (95.0f - 150.0f * t) / kRate;
            s[i] = Pcm(0.8f * std::sin(phase) * std::exp(-t * 18.0f) + 0.2f * Noise() * std::exp(-t * 90.0f));
        }
        return s;
    }

    // horror switched off: a soft two-note chime of relief
    static Sound HorrorOff()
    {
        Sound s = Make(0.9f);
        for (size_t i = 0; i < s.size(); i++)
        {
            float t = i / (float)kRate, t2 = t - 0.18f;
            float a = std::sin(2.0f * kPi * 523.0f * t) * std::exp(-t * 5.0f);
            float b = t2 > 0.0f ? std::sin(2.0f * kPi * 784.0f * t2) * std::exp(-t2 * 5.0f) : 0.0f;
            s[i] = Pcm(0.35f * (a + b));
        }
        return s;
    }
}

// plays sounds on top of each other from a small mixer thread
struct Audio
{
    struct Voice { const Sound* data; size_t pos; float volume; };

    std::vector<Voice> voices;
    std::mutex         lock;
    HWAVEOUT           out = nullptr;
    static const int   kBuffers = 4, kFrames = 1024;
    WAVEHDR            hdr[kBuffers] = {};
    short              pcm[kBuffers][kFrames] = {};
    std::thread        worker;
    std::atomic<bool>  running{ false };
    bool               muted = false;

    bool Init()
    {
        WAVEFORMATEX fmt = {};
        fmt.wFormatTag      = WAVE_FORMAT_PCM;
        fmt.nChannels       = 1;
        fmt.nSamplesPerSec  = Sfx::kRate;
        fmt.wBitsPerSample  = 16;
        fmt.nBlockAlign     = 2;
        fmt.nAvgBytesPerSec = Sfx::kRate * 2;
        if (waveOutOpen(&out, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) { out = nullptr; return false; }
        for (int i = 0; i < kBuffers; i++)
        {
            std::memset(&hdr[i], 0, sizeof(WAVEHDR));
            hdr[i].lpData = (LPSTR)pcm[i];
            hdr[i].dwBufferLength = sizeof(pcm[i]);
            waveOutPrepareHeader(out, &hdr[i], sizeof(WAVEHDR));
            hdr[i].dwFlags |= WHDR_DONE;     // free to fill
        }
        running = true;
        worker = std::thread([this] { Mix(); });
        return true;
    }

    void Play(const Sound& s, float volume = 1.0f)
    {
        if (!out || muted) return;
        std::lock_guard<std::mutex> g(lock);
        if (voices.size() < 12) voices.push_back({ &s, 0, volume });
    }

    // M: mute / unmute (a mute silences the sounds that are playing right now, too)
    void SetMuted(bool m)
    {
        muted = m;
        if (m) { std::lock_guard<std::mutex> g(lock); voices.clear(); }
    }

    void Shutdown()
    {
        if (!out) return;
        running = false;
        if (worker.joinable()) worker.join();
        waveOutReset(out);
        for (int i = 0; i < kBuffers; i++) waveOutUnprepareHeader(out, &hdr[i], sizeof(WAVEHDR));
        waveOutClose(out);
        out = nullptr;
    }

    void Mix()
    {
        while (running)
        {
            bool did = false;
            for (int b = 0; b < kBuffers && running; b++)
            {
                if (!(hdr[b].dwFlags & WHDR_DONE)) continue;
                float mix[kFrames] = {};
                {
                    std::lock_guard<std::mutex> g(lock);
                    for (Voice& v : voices)
                        for (int i = 0; i < kFrames && v.pos < v.data->size(); i++, v.pos++)
                            mix[i] += (*v.data)[v.pos] * v.volume;
                    for (size_t k = voices.size(); k-- > 0;)
                        if (voices[k].pos >= voices[k].data->size()) voices.erase(voices.begin() + k);
                }
                for (int i = 0; i < kFrames; i++)
                    pcm[b][i] = (short)std::fmax(-32000.0f, std::fmin(32000.0f, mix[i]));
                hdr[b].dwFlags &= ~WHDR_DONE;
                waveOutWrite(out, &hdr[b], sizeof(WAVEHDR));
                did = true;
            }
            if (!did) Sleep(4);
        }
    }
};
