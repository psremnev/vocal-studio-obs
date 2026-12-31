#pragma once

#include <string>
#include <vector>

struct AudioPreset {
    std::string id;
    std::string name;

    // 1. Чистота и защита от шума
    bool noise_suppress_en;
    float noise_suppress_pct; // 0..100 %
    bool gate_en;
    float gate_threshold_db;  // -80..0 дБ
    bool hpf_en;
    float hpf_freq_hz;        // 40..200 Гц

    // 2. Тембр и характер
    bool warmth_en;
    float warmth_pct;         // 0..100 %
    bool eq_en;
    float eq_bass_db;         // -12..+12 дБ (120 Гц)
    float eq_presence_db;     // -12..+12 дБ (3.5 кГц)
    float eq_air_db;          // -12..+12 дБ (10 кГц)
    bool deesser_en;
    float deesser_pct;        // 0..100 %

    // 3. Плотность и громкость
    bool autogain_en;
    float autogain_pct;       // 0..100 %
    bool comp_en;
    float comp_ratio;         // 1.0..10.0 : 1
    float output_gain_db;     // -12..+24 дБ
    bool limiter_en;          // Порог -1.0 дБ

    // 4. Пространство (вокал)
    bool reverb_en;
    float reverb_mix_pct;     // 0..50 %
    int reverb_type;          // 0 = Room (Комната), 1 = Plate (Плейт), 2 = Hall (Зал)
};

inline const std::vector<AudioPreset>& GetAudioPresets() {
    static const std::vector<AudioPreset> presets = {
        {
            "stream_podcast", "Стрим / Подкаст",
            true, 30.0f, true, -45.0f, true, 85.0f,
            true, 30.0f, true, 2.5f, 2.0f, 1.5f, true, 30.0f,
            true, 35.0f, true, 4.0f, 3.5f, true,
            false, 0.0f, 0
        },
        {
            "radio_bass", "Радио-диктор (Broadcast Bass)",
            true, 35.0f, true, -42.0f, true, 75.0f,
            true, 55.0f, true, 5.0f, 1.5f, 1.0f, true, 35.0f,
            true, 45.0f, true, 5.5f, 4.5f, true,
            false, 0.0f, 0
        },
        {
            "vocal_studio", "Вокал: Студийный",
            true, 20.0f, true, -50.0f, true, 70.0f,
            true, 20.0f, true, 1.0f, 1.5f, 3.0f, true, 45.0f,
            false, 0.0f, true, 3.0f, 2.5f, true,
            true, 18.0f, 0
        },
        {
            "vocal_acoustic", "Вокал: Акустический / Кавер",
            true, 15.0f, true, -55.0f, true, 65.0f,
            true, 40.0f, true, 2.0f, 0.5f, 2.5f, true, 50.0f,
            false, 0.0f, true, 2.5f, 2.0f, true,
            true, 25.0f, 2
        },
        {
            "vocal_pop", "Вокал: Поп / Яркий",
            true, 25.0f, true, -48.0f, true, 80.0f,
            true, 25.0f, true, 0.5f, 3.0f, 4.5f, true, 55.0f,
            true, 20.0f, true, 4.0f, 3.0f, true,
            true, 20.0f, 1
        },
        {
            "gaming_discord", "Игровой / Discord (Шумная комната)",
            true, 65.0f, true, -35.0f, true, 110.0f,
            true, 15.0f, true, 0.0f, 2.5f, 0.5f, true, 25.0f,
            true, 40.0f, true, 4.5f, 3.0f, true,
            false, 0.0f, 0
        },
        {
            "voiceover_youtube", "Озвучка / YouTube",
            true, 25.0f, true, -48.0f, true, 80.0f,
            true, 20.0f, true, 1.5f, 1.5f, 2.0f, true, 35.0f,
            true, 25.0f, true, 3.5f, 3.0f, true,
            false, 0.0f, 0
        },
        {
            "interview_talk", "Интервью / Разговор",
            true, 30.0f, true, -46.0f, true, 85.0f,
            true, 15.0f, true, 0.5f, 2.0f, 1.0f, true, 30.0f,
            true, 50.0f, true, 3.0f, 2.5f, true,
            false, 0.0f, 0
        },
        {
            "asmr_whisper", "ASMR / Шепот",
            true, 15.0f, false, -75.0f, true, 55.0f,
            true, 30.0f, true, 2.0f, 1.0f, 4.5f, true, 40.0f,
            true, 60.0f, true, 3.5f, 8.0f, true,
            false, 0.0f, 0
        },
        {
            "bypass_protect", "Байпас / Только защита",
            false, 0.0f, false, -60.0f, false, 60.0f,
            false, 0.0f, false, 0.0f, 0.0f, 0.0f, false, 0.0f,
            false, 0.0f, false, 1.0f, 0.0f, true,
            false, 0.0f, 0
        }
    };
    return presets;
}
