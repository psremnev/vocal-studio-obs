#pragma once

#include <string>
#include <vector>
#include <cstdint>

struct VideoPreset {
    std::string id;
    std::string name;

    // 1. Свет и экспозиция
    bool light_en;
    float exposure;       // -1.0 .. +1.0
    float contrast;       // 0.5 .. 1.5
    float shadows;        // -0.5 .. +0.5

    // 2. Цвет и баланс белого
    bool color_en;
    float temperature;    // -1.0 (холодный) .. +1.0 (теплый)
    float tint;           // -1.0 .. +1.0
    float vibrance;       // 0.0 .. 2.0 (1.0 = норма)
    float monochrome;     // 0.0 .. 1.0 (1.0 = Ч/Б)

    // 3. Портрет и детализация
    bool portrait_en;
    float skin_smooth;    // 0.0 .. 1.0
    float sharpen;        // 0.0 .. 1.0
    float bg_blur;        // 0.0 .. 1.0 (портретное размытие краев/фона)

    // 4. Кино-эффекты
    bool cinema_en;
    float vignette;       // 0.0 .. 1.0
    float teal_orange;    // 0.0 .. 1.0
};

struct CameraSlot {
    std::string name;
    float pos_x = 1480.0f;
    float pos_y = 760.0f;
    float scale_pct = 22.0f;      // Масштаб окна в сцене (%)
    float crop_left = 0.0f;       // Обрезка (%)
    float crop_right = 0.0f;
    float crop_top = 0.0f;
    float crop_bottom = 0.0f;
    float zoom_pct = 100.0f;      // Цифровой зум внутри рамки (100..250%)
    float roundness_pct = 100.0f; // Скругление (0 = прямоугольник, 100 = круг/овал)
    float border_px = 4.0f;       // Толщина обводки
    uint32_t border_color = 0xFF7C3AED; // ABGR цвет обводки
    std::string preset_id = "stream_natural";
};

inline const std::vector<VideoPreset>& GetVideoPresets() {
    static const std::vector<VideoPreset> presets = {
        {
            "stream_natural", "Стрим / Естественный",
            true, 0.05f, 1.06f, 0.05f,
            true, 0.04f, 0.0f, 1.12f, 0.0f,
            true, 0.15f, 0.25f, 0.0f,
            false, 0.0f, 0.0f
        },
        {
            "cinematic_teal", "Киношный (Teal & Orange)",
            true, 0.0f, 1.14f, -0.05f,
            true, 0.08f, 0.02f, 1.15f, 0.0f,
            true, 0.20f, 0.20f, 0.35f,
            true, 0.30f, 0.65f
        },
        {
            "warm_cozy", "Теплый ламповый (Cozy)",
            true, 0.06f, 1.04f, 0.08f,
            true, 0.28f, 0.05f, 1.10f, 0.0f,
            true, 0.25f, 0.15f, 0.25f,
            true, 0.22f, 0.0f
        },
        {
            "cool_cyber", "Холодный техно / Киберпанк",
            true, 0.02f, 1.16f, 0.0f,
            true, -0.25f, 0.12f, 1.30f, 0.0f,
            true, 0.10f, 0.35f, 0.20f,
            true, 0.25f, 0.20f
        },
        {
            "studio_portrait", "Студийный портрет (Beauty)",
            true, 0.10f, 1.05f, 0.12f,
            true, 0.10f, 0.03f, 1.08f, 0.0f,
            true, 0.55f, 0.20f, 0.55f,
            true, 0.15f, 0.0f
        },
        {
            "low_light", "Ночной / Слабый свет",
            true, 0.32f, 1.10f, 0.22f,
            true, 0.05f, 0.0f, 1.05f, 0.0f,
            true, 0.40f, 0.10f, 0.15f,
            false, 0.0f, 0.0f
        },
        {
            "noir_bw", "Ч/Б Нуар (Monochrome)",
            true, 0.0f, 1.32f, -0.10f,
            true, 0.0f, 0.0f, 1.0f, 1.0f,
            true, 0.15f, 0.30f, 0.25f,
            true, 0.42f, 0.0f
        },
        {
            "bypass_orig", "Байпас / Оригинал",
            false, 0.0f, 1.0f, 0.0f,
            false, 0.0f, 0.0f, 1.0f, 0.0f,
            false, 0.0f, 0.0f, 0.0f,
            false, 0.0f, 0.0f
        }
    };
    return presets;
}
