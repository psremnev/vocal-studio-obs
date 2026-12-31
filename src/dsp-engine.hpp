#pragma once

#include <cmath>
#include <algorithm>
#include <vector>
#include <array>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

struct Biquad {
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;

    void reset() { z1 = z2 = 0.0f; }

    float process(float in) {
        float out = in * b0 + z1;
        z1 = in * b1 + z2 - a1 * out;
        z2 = in * b2 - a2 * out;
        return out;
    }

    void setHighPass(float sampleRate, float freq, float q = 0.707f) {
        float w0 = 2.0f * (float)M_PI * std::clamp(freq, 20.0f, sampleRate * 0.45f) / sampleRate;
        float alpha = std::sin(w0) / (2.0f * q);
        float cosw0 = std::cos(w0);
        float a0 = 1.0f + alpha;
        b0 = ((1.0f + cosw0) / 2.0f) / a0;
        b1 = (-(1.0f + cosw0)) / a0;
        b2 = ((1.0f + cosw0) / 2.0f) / a0;
        a1 = (-2.0f * cosw0) / a0;
        a2 = (1.0f - alpha) / a0;
    }

    void setPeaking(float sampleRate, float freq, float q, float gainDb) {
        float A = std::pow(10.0f, gainDb / 40.0f);
        float w0 = 2.0f * (float)M_PI * std::clamp(freq, 20.0f, sampleRate * 0.45f) / sampleRate;
        float alpha = std::sin(w0) / (2.0f * q);
        float cosw0 = std::cos(w0);
        float a0 = 1.0f + alpha / A;
        b0 = (1.0f + alpha * A) / a0;
        b1 = (-2.0f * cosw0) / a0;
        b2 = (1.0f - alpha * A) / a0;
        a1 = (-2.0f * cosw0) / a0;
        a2 = (1.0f - alpha / A) / a0;
    }

    void setHighShelf(float sampleRate, float freq, float gainDb) {
        float A = std::pow(10.0f, gainDb / 40.0f);
        float w0 = 2.0f * (float)M_PI * std::clamp(freq, 20.0f, sampleRate * 0.45f) / sampleRate;
        float alpha = std::sin(w0) / 2.0f * std::sqrt(2.0f);
        float cosw0 = std::cos(w0);
        float sqrtA2 = 2.0f * std::sqrt(A) * alpha;
        float a0 = (A + 1.0f) - (A - 1.0f) * cosw0 + sqrtA2;
        b0 = (A * ((A + 1.0f) + (A - 1.0f) * cosw0 + sqrtA2)) / a0;
        b1 = (-2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosw0)) / a0;
        b2 = (A * ((A + 1.0f) + (A - 1.0f) * cosw0 - sqrtA2)) / a0;
        a1 = (2.0f * ((A - 1.0f) - (A + 1.0f) * cosw0)) / a0;
        a2 = ((A + 1.0f) - (A - 1.0f) * cosw0 - sqrtA2) / a0;
    }

    void setBandPass(float sampleRate, float freq, float q) {
        float w0 = 2.0f * (float)M_PI * std::clamp(freq, 20.0f, sampleRate * 0.45f) / sampleRate;
        float alpha = std::sin(w0) / (2.0f * q);
        float cosw0 = std::cos(w0);
        float a0 = 1.0f + alpha;
        b0 = alpha / a0;
        b1 = 0.0f;
        b2 = -alpha / a0;
        a1 = (-2.0f * cosw0) / a0;
        a2 = (1.0f - alpha) / a0;
    }
};

struct SimpleReverb {
    static constexpr int NUM_COMBS = 4;
    std::array<std::vector<float>, NUM_COMBS> buffers;
    std::array<int, NUM_COMBS> indices{};
    std::array<float, NUM_COMBS> filterStore{};
    float feedback = 0.78f;
    float damp = 0.35f;

    void init(float sampleRate, int type) {
        const int baseDelays[NUM_COMBS] = {1557, 1617, 1491, 1422};
        float scale = sampleRate / 44100.0f;
        float roomScale = (type == 0) ? 0.75f : (type == 1 ? 1.0f : 1.35f);
        feedback = (type == 0) ? 0.72f : (type == 1 ? 0.80f : 0.86f);
        damp = (type == 1) ? 0.20f : 0.40f;

        for (int i = 0; i < NUM_COMBS; ++i) {
            int size = std::max(16, (int)(baseDelays[i] * scale * roomScale));
            if ((int)buffers[i].size() != size) {
                buffers[i].assign(size, 0.0f);
                indices[i] = 0;
                filterStore[i] = 0.0f;
            }
        }
    }

    float process(float input) {
        float out = 0.0f;
        for (int i = 0; i < NUM_COMBS; ++i) {
            auto& buf = buffers[i];
            if (buf.empty()) continue;
            int idx = indices[i];
            float delayed = buf[idx];
            filterStore[i] = (delayed * (1.0f - damp)) + (filterStore[i] * damp);
            buf[idx] = input + (filterStore[i] * feedback);
            indices[i] = (idx + 1) % (int)buf.size();
            out += delayed;
        }
        return out * 0.25f;
    }
};

class VocalDspChannel {
public:
    Biquad hpf;
    Biquad eqLow;
    Biquad eqMid;
    Biquad eqHigh;
    Biquad sibilanceDetector;
    SimpleReverb reverb;

    float gateEnv = 0.0f;
    float noiseFloor = 0.001f;
    float deessEnv = 0.0f;
    float agcGain = 1.0f;
    float compEnv = 0.0f;
    float limEnv = 0.0f;

    void updateFilters(float sr, float hpfHz, float bassDb, float presDb, float airDb, int revType) {
        hpf.setHighPass(sr, hpfHz);
        eqLow.setPeaking(sr, 120.0f, 0.9f, bassDb);
        eqMid.setPeaking(sr, 3500.0f, 1.2f, presDb);
        eqHigh.setHighShelf(sr, 10000.0f, airDb);
        sibilanceDetector.setBandPass(sr, 6800.0f, 2.0f);
        reverb.init(sr, revType);
    }

    float processSample(float in, float sr,
                        bool nsEn, float nsPct,
                        bool gateEn, float gateThreshDb,
                        bool hpfEn,
                        bool warmthEn, float warmthPct,
                        bool eqEn,
                        bool deessEn, float deessPct,
                        bool agcEn, float agcPct,
                        bool compEn, float compRatio,
                        float outGainDb, bool limEn,
                        bool revEn, float revMixPct) {
        float x = in;

        // 1. HPF (срез низкочастотного гула)
        if (hpfEn) {
            x = hpf.process(x);
        }

        float absX = std::fabs(x);

        // 2. Адаптивный шумодав (подавление фонового шипения)
        if (nsEn && nsPct > 0.1f) {
            if (absX < noiseFloor * 1.5f) {
                noiseFloor = noiseFloor * 0.999f + absX * 0.001f;
            } else {
                noiseFloor = noiseFloor * 0.99995f + absX * 0.00005f;
            }
            float thresh = noiseFloor * (1.5f + (nsPct / 100.0f) * 4.5f);
            if (absX < thresh) {
                float atten = std::clamp(absX / (thresh + 1e-6f), 0.0f, 1.0f);
                float strength = nsPct / 100.0f;
                x *= (1.0f - strength) + strength * (atten * atten);
            }
        }

        // 3. Noise Gate (отсечка клавиатуры и пауз)
        if (gateEn) {
            float threshLin = std::pow(10.0f, gateThreshDb / 20.0f);
            float target = (std::fabs(x) >= threshLin) ? 1.0f : 0.0f;
            float coeff = (target > gateEnv) ? 0.02f : (1.0f - std::exp(-1.0f / (0.08f * sr)));
            gateEnv += coeff * (target - gateEnv);
            x *= gateEnv;
        }

        // 4. Де-эссер (смягчение свистящих «С/Ц/Ш»)
        if (deessEn && deessPct > 0.1f) {
            float sib = std::fabs(sibilanceDetector.process(x));
            deessEnv = 0.95f * deessEnv + 0.05f * sib;
            float sibThresh = 0.03f;
            if (deessEnv > sibThresh) {
                float over = (deessEnv - sibThresh) / (deessEnv + 1e-6f);
                float reduction = 1.0f - std::clamp(over * (deessPct / 100.0f) * 1.8f, 0.0f, 0.75f);
                x *= reduction;
            }
        }

        // 5. Эквалайзер (Бас / Читаемость / Воздух)
        if (eqEn) {
            x = eqLow.process(x);
            x = eqMid.process(x);
            x = eqHigh.process(x);
        }

        // 6. Ламповая теплота (мягкая сатурация гармониками)
        if (warmthEn && warmthPct > 0.1f) {
            float drive = 1.0f + (warmthPct / 100.0f) * 2.2f;
            x = std::tanh(x * drive) / std::tanh(drive);
        }

        // 7. Auto-Gain (плавное выравнивание дистанции до микрофона)
        if (agcEn && agcPct > 0.1f) {
            float level = std::fabs(x);
            if (level > 0.005f) {
                float targetLevel = 0.18f;
                float desiredGain = std::clamp(targetLevel / level, 0.4f, 3.0f);
                float maxGain = 1.0f + (agcPct / 100.0f) * 1.8f;
                desiredGain = std::min(desiredGain, maxGain);
                agcGain += 0.0003f * (desiredGain - agcGain);
            }
            x *= agcGain;
        }

        // 8. Компрессор (плотность голоса)
        if (compEn && compRatio > 1.01f) {
            float level = std::fabs(x);
            float attack = 1.0f - std::exp(-1.0f / (0.005f * sr));
            float release = 1.0f - std::exp(-1.0f / (0.090f * sr));
            compEnv += ((level > compEnv) ? attack : release) * (level - compEnv);

            float compThresh = 0.12f; // ~ -18.4 дБ
            if (compEnv > compThresh) {
                float overDb = 20.0f * std::log10(compEnv / compThresh);
                float gainReductionDb = overDb * (1.0f - 1.0f / compRatio);
                x *= std::pow(10.0f, -gainReductionDb / 20.0f);
            }
        }

        // 9. Студийный ревербератор (для вокала)
        if (revEn && revMixPct > 0.1f) {
            float wet = reverb.process(x);
            float mix = std::clamp(revMixPct / 100.0f, 0.0f, 0.6f);
            x = x * (1.0f - mix * 0.5f) + wet * mix;
        }

        // 10. Выходное усиление (Gain)
        x *= std::pow(10.0f, outGainDb / 20.0f);

        // 11. Защита от клиппинга (Лимитер на -1.0 дБ = 0.891)
        if (limEn) {
            const float ceiling = 0.89125f;
            float peak = std::fabs(x);
            limEnv = std::max(peak, limEnv * 0.995f);
            if (limEnv > ceiling) {
                x *= (ceiling / limEnv);
            }
        }

        return x;
    }
};
