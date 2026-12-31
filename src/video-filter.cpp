#include <obs-module.h>
#include <graphics/vec2.h>
#include "video-presets.hpp"
#include "plugin-helpers.hpp"

#include <array>
#include <string>
#include <cmath>
#include <algorithm>

struct CamMasterData {
    obs_source_t* context = nullptr;
    gs_effect_t* effect = nullptr;

    std::array<obs_hotkey_id, 6> slot_hotkeys{};
    std::array<CameraSlot, 6> slots;
    int active_slot = 0;

    bool is_applying = false;
    bool compare_original = false;
    std::string preset_id = "stream_natural";

    // Текущие и целевые параметры для плавной анимации
    float cur_pos_x = 1480.0f, target_pos_x = 1480.0f;
    float cur_pos_y = 760.0f,  target_pos_y = 760.0f;
    float cur_scale = 22.0f,   target_scale = 22.0f;
    float cur_zoom  = 100.0f,  target_zoom  = 100.0f;
    float cur_round = 100.0f,  target_round = 100.0f;
    float cur_border = 4.0f,   target_border = 4.0f;

    float crop_left = 0.0f, crop_right = 0.0f, crop_top = 0.0f, crop_bottom = 0.0f;
    uint32_t border_color = 0xFF7C3AED;
    bool animate_move = true;

    // Параметры цветокоррекции
    bool light_en = true;
    float exposure = 0.05f, contrast = 1.06f, shadows = 0.05f;
    bool color_en = true;
    float temperature = 0.04f, tint = 0.0f, vibrance = 1.12f, monochrome = 0.0f;
    bool portrait_en = true;
    float skin_smooth = 0.15f, sharpen = 0.25f, bg_blur = 0.0f;
    bool cinema_en = false;
    float vignette = 0.0f, teal_orange = 0.0f;
};

// Поиск элемента сцены (obs_sceneitem_t) для управления позицией и масштабом камеры
static obs_sceneitem_t* find_parent_sceneitem(obs_source_t* filter) {
    obs_source_t* parent = obs_filter_get_parent(filter);
    if (!parent) return nullptr;

    obs_source_t* scene_src = obs_frontend_get_current_scene();
    if (!scene_src) return nullptr;

    obs_scene_t* scene = obs_scene_from_source(scene_src);
    obs_sceneitem_t* item = obs_scene_find_source(scene, obs_source_get_name(parent));
    obs_source_release(scene_src);
    return item;
}

static void apply_video_preset_to_settings(obs_data_t* settings, const VideoPreset& p) {
    obs_data_set_bool(settings, "light_en", p.light_en);
    obs_data_set_double(settings, "exposure", p.exposure);
    obs_data_set_double(settings, "contrast", p.contrast);
    obs_data_set_double(settings, "shadows", p.shadows);

    obs_data_set_bool(settings, "color_en", p.color_en);
    obs_data_set_double(settings, "temperature", p.temperature);
    obs_data_set_double(settings, "tint", p.tint);
    obs_data_set_double(settings, "vibrance", p.vibrance);
    obs_data_set_double(settings, "monochrome", p.monochrome);

    obs_data_set_bool(settings, "portrait_en", p.portrait_en);
    obs_data_set_double(settings, "skin_smooth", p.skin_smooth);
    obs_data_set_double(settings, "sharpen", p.sharpen);
    obs_data_set_double(settings, "bg_blur", p.bg_blur);

    obs_data_set_bool(settings, "cinema_en", p.cinema_en);
    obs_data_set_double(settings, "vignette", p.vignette);
    obs_data_set_double(settings, "teal_orange", p.teal_orange);
}

static void save_slots_to_settings(obs_data_t* settings, const CamMasterData* f) {
    for (int i = 0; i < 6; ++i) {
        std::string prefix = "slot_" + std::to_string(i) + "_";
        const auto& s = f->slots[i];
        obs_data_set_double(settings, (prefix + "x").c_str(), s.pos_x);
        obs_data_set_double(settings, (prefix + "y").c_str(), s.pos_y);
        obs_data_set_double(settings, (prefix + "scale").c_str(), s.scale_pct);
        obs_data_set_double(settings, (prefix + "crop_l").c_str(), s.crop_left);
        obs_data_set_double(settings, (prefix + "crop_r").c_str(), s.crop_right);
        obs_data_set_double(settings, (prefix + "crop_t").c_str(), s.crop_top);
        obs_data_set_double(settings, (prefix + "crop_b").c_str(), s.crop_bottom);
        obs_data_set_double(settings, (prefix + "zoom").c_str(), s.zoom_pct);
        obs_data_set_double(settings, (prefix + "round").c_str(), s.roundness_pct);
        obs_data_set_double(settings, (prefix + "border").c_str(), s.border_px);
        obs_data_set_int(settings, (prefix + "color").c_str(), s.border_color);
        obs_data_set_string(settings, (prefix + "preset").c_str(), s.preset_id.c_str());
    }
}

static void activate_slot(CamMasterData* f, int idx, obs_data_t* settings = nullptr) {
    if (idx < 0 || idx >= 6) return;
    f->active_slot = idx;
    const auto& s = f->slots[idx];

    f->target_pos_x = s.pos_x;
    f->target_pos_y = s.pos_y;
    f->target_scale = s.scale_pct;
    f->target_zoom = s.zoom_pct;
    f->target_round = s.roundness_pct;
    f->target_border = s.border_px;

    f->crop_left = s.crop_left;
    f->crop_right = s.crop_right;
    f->crop_top = s.crop_top;
    f->crop_bottom = s.crop_bottom;
    f->border_color = s.border_color;
    f->preset_id = s.preset_id;

    if (!f->animate_move) {
        f->cur_pos_x = f->target_pos_x;
        f->cur_pos_y = f->target_pos_y;
        f->cur_scale = f->target_scale;
        f->cur_zoom = f->target_zoom;
        f->cur_round = f->target_round;
        f->cur_border = f->target_border;
    }

    if (settings) {
        f->is_applying = true;
        obs_data_set_int(settings, "active_slot", idx);
        obs_data_set_double(settings, "pos_x", s.pos_x);
        obs_data_set_double(settings, "pos_y", s.pos_y);
        obs_data_set_double(settings, "scale_pct", s.scale_pct);
        obs_data_set_double(settings, "crop_left", s.crop_left);
        obs_data_set_double(settings, "crop_right", s.crop_right);
        obs_data_set_double(settings, "crop_top", s.crop_top);
        obs_data_set_double(settings, "crop_bottom", s.crop_bottom);
        obs_data_set_double(settings, "zoom_pct", s.zoom_pct);
        obs_data_set_double(settings, "roundness_pct", s.roundness_pct);
        obs_data_set_double(settings, "border_px", s.border_px);
        obs_data_set_int(settings, "border_color", s.border_color);
        obs_data_set_string(settings, "preset", s.preset_id.c_str());

        for (const auto& p : GetVideoPresets()) {
            if (p.id == s.preset_id) {
                apply_video_preset_to_settings(settings, p);
                break;
            }
        }
        f->is_applying = false;
    }
}

static const char* cammaster_get_name(void*) {
    return "CamMaster Pro (Камера, Слоты и Пресеты)";
}

static void cammaster_update(void* data, obs_data_t* settings) {
    auto* f = static_cast<CamMasterData*>(data);

    f->compare_original = obs_data_get_bool(settings, "compare_original");
    f->animate_move = obs_data_get_bool(settings, "animate_move");
    f->preset_id = obs_data_get_string(settings, "preset");

    f->light_en = obs_data_get_bool(settings, "light_en");
    f->exposure = (float)obs_data_get_double(settings, "exposure");
    f->contrast = (float)obs_data_get_double(settings, "contrast");
    f->shadows = (float)obs_data_get_double(settings, "shadows");

    f->color_en = obs_data_get_bool(settings, "color_en");
    f->temperature = (float)obs_data_get_double(settings, "temperature");
    f->tint = (float)obs_data_get_double(settings, "tint");
    f->vibrance = (float)obs_data_get_double(settings, "vibrance");
    f->monochrome = (float)obs_data_get_double(settings, "monochrome");

    f->portrait_en = obs_data_get_bool(settings, "portrait_en");
    f->skin_smooth = (float)obs_data_get_double(settings, "skin_smooth");
    f->sharpen = (float)obs_data_get_double(settings, "sharpen");
    f->bg_blur = (float)obs_data_get_double(settings, "bg_blur");

    f->cinema_en = obs_data_get_bool(settings, "cinema_en");
    f->vignette = (float)obs_data_get_double(settings, "vignette");
    f->teal_orange = (float)obs_data_get_double(settings, "teal_orange");

    // Обновляем параметры текущего активного слота
    int idx = std::clamp((int)obs_data_get_int(settings, "active_slot"), 0, 5);
    f->active_slot = idx;
    auto& s = f->slots[idx];

    s.pos_x = (float)obs_data_get_double(settings, "pos_x");
    s.pos_y = (float)obs_data_get_double(settings, "pos_y");
    s.scale_pct = (float)obs_data_get_double(settings, "scale_pct");
    s.crop_left = (float)obs_data_get_double(settings, "crop_left");
    s.crop_right = (float)obs_data_get_double(settings, "crop_right");
    s.crop_top = (float)obs_data_get_double(settings, "crop_top");
    s.crop_bottom = (float)obs_data_get_double(settings, "crop_bottom");
    s.zoom_pct = (float)obs_data_get_double(settings, "zoom_pct");
    s.roundness_pct = (float)obs_data_get_double(settings, "roundness_pct");
    s.border_px = (float)obs_data_get_double(settings, "border_px");
    s.border_color = (uint32_t)obs_data_get_int(settings, "border_color");
    s.preset_id = f->preset_id;

    f->target_pos_x = s.pos_x;
    f->target_pos_y = s.pos_y;
    f->target_scale = s.scale_pct;
    f->target_zoom = s.zoom_pct;
    f->target_round = s.roundness_pct;
    f->target_border = s.border_px;

    f->crop_left = s.crop_left;
    f->crop_right = s.crop_right;
    f->crop_top = s.crop_top;
    f->crop_bottom = s.crop_bottom;
    f->border_color = s.border_color;

    save_slots_to_settings(settings, f);
}

static void* cammaster_create(obs_data_t* settings, obs_source_t* source) {
    auto* f = new CamMasterData();
    f->context = source;

    obs_enter_graphics();
    char* effect_path = obs_module_file("effects/cammaster.effect");
    f->effect = gs_effect_create_from_file(effect_path, nullptr);
    bfree(effect_path);
    obs_leave_graphics();

    // Инициализируем 6 стартовых слотов
    f->slots[0] = {"Слот 1: Игра (Круг в углу)", 1500.0f, 760.0f, 22.0f, 15.0f, 15.0f, 0.0f, 0.0f, 115.0f, 100.0f, 4.0f, 0xFF7C3AED, "stream_natural"};
    f->slots[1] = {"Слот 2: Общение (Крупное окно)", 360.0f, 140.0f, 62.0f, 0.0f, 0.0f, 0.0f, 0.0f, 100.0f, 18.0f, 3.0f, 0xFF3B82F6, "cinematic_teal"};
    f->slots[2] = {"Слот 3: Крупный план (Зум)", 460.0f, 180.0f, 52.0f, 10.0f, 10.0f, 5.0f, 5.0f, 145.0f, 25.0f, 3.0f, 0xFF10B981, "studio_portrait"};
    f->slots[3] = {"Слот 4: Свободный 1", 40.0f, 40.0f, 25.0f, 0.0f, 0.0f, 0.0f, 0.0f, 100.0f, 20.0f, 3.0f, 0xFFF59E0B, "stream_natural"};
    f->slots[4] = {"Слот 5: Свободный 2", 1400.0f, 40.0f, 25.0f, 0.0f, 0.0f, 0.0f, 0.0f, 100.0f, 20.0f, 3.0f, 0xFFEC4899, "warm_cozy"};
    f->slots[5] = {"Слот 6: На весь экран", 0.0f, 0.0f, 100.0f, 0.0f, 0.0f, 0.0f, 0.0f, 100.0f, 0.0f, 0.0f, 0xFFFFFFFF, "stream_natural"};

    // Загружаем сохраненные слоты из настроек OBS
    for (int i = 0; i < 6; ++i) {
        std::string prefix = "slot_" + std::to_string(i) + "_";
        if (obs_data_has_user_value(settings, (prefix + "x").c_str())) {
            f->slots[i].pos_x = (float)obs_data_get_double(settings, (prefix + "x").c_str());
            f->slots[i].pos_y = (float)obs_data_get_double(settings, (prefix + "y").c_str());
            f->slots[i].scale_pct = (float)obs_data_get_double(settings, (prefix + "scale").c_str());
            f->slots[i].crop_left = (float)obs_data_get_double(settings, (prefix + "crop_l").c_str());
            f->slots[i].crop_right = (float)obs_data_get_double(settings, (prefix + "crop_r").c_str());
            f->slots[i].crop_top = (float)obs_data_get_double(settings, (prefix + "crop_t").c_str());
            f->slots[i].crop_bottom = (float)obs_data_get_double(settings, (prefix + "crop_b").c_str());
            f->slots[i].zoom_pct = (float)obs_data_get_double(settings, (prefix + "zoom").c_str());
            f->slots[i].roundness_pct = (float)obs_data_get_double(settings, (prefix + "round").c_str());
            f->slots[i].border_px = (float)obs_data_get_double(settings, (prefix + "border").c_str());
            f->slots[i].border_color = (uint32_t)obs_data_get_int(settings, (prefix + "color").c_str());
            f->slots[i].preset_id = obs_data_get_string(settings, (prefix + "preset").c_str());
        }

        // Регистрируем горячую клавишу в OBS для каждого слота
        std::string hk_id = "CamMaster.Slot" + std::to_string(i + 1);
        std::string hk_desc = "CamMaster: Переключить на Слот " + std::to_string(i + 1);
        f->slot_hotkeys[i] = obs_hotkey_register_source(
            source, hk_id.c_str(), hk_desc.c_str(),
            [](void* data, obs_hotkey_id id, obs_hotkey_t*, bool pressed) {
                if (!pressed) return;
                auto* cam = static_cast<CamMasterData*>(data);
                for (int k = 0; k < 6; ++k) {
                    if (cam->slot_hotkeys[k] == id) {
                        obs_data_t* st = obs_source_get_settings(cam->context);
                        activate_slot(cam, k, st);
                        obs_data_release(st);
                        break;
                    }
                }
            },
            f
        );
    }

    cammaster_update(f, settings);
    f->cur_pos_x = f->target_pos_x;
    f->cur_pos_y = f->target_pos_y;
    f->cur_scale = f->target_scale;
    f->cur_zoom = f->target_zoom;
    f->cur_round = f->target_round;
    f->cur_border = f->target_border;

    return f;
}

static void cammaster_destroy(void* data) {
    auto* f = static_cast<CamMasterData*>(data);
    for (auto hk : f->slot_hotkeys) {
        if (hk != OBS_INVALID_HOTKEY_ID) obs_hotkey_unregister(hk);
    }
    if (f->effect) {
        obs_enter_graphics();
        gs_effect_destroy(f->effect);
        obs_leave_graphics();
    }
    delete f;
}

static void cammaster_defaults(obs_data_t* settings) {
    obs_data_set_default_string(settings, "preset", "stream_natural");
    obs_data_set_default_bool(settings, "compare_original", false);
    obs_data_set_default_bool(settings, "animate_move", true);
    obs_data_set_default_int(settings, "active_slot", 0);

    obs_data_set_default_double(settings, "pos_x", 1500.0);
    obs_data_set_default_double(settings, "pos_y", 760.0);
    obs_data_set_default_double(settings, "scale_pct", 22.0);
    obs_data_set_default_double(settings, "crop_left", 15.0);
    obs_data_set_default_double(settings, "crop_right", 15.0);
    obs_data_set_default_double(settings, "crop_top", 0.0);
    obs_data_set_default_double(settings, "crop_bottom", 0.0);
    obs_data_set_default_double(settings, "zoom_pct", 115.0);
    obs_data_set_default_double(settings, "roundness_pct", 100.0);
    obs_data_set_default_double(settings, "border_px", 4.0);
    obs_data_set_default_int(settings, "border_color", 0xFF7C3AED);

    const auto& p = GetVideoPresets()[0];
    obs_data_set_default_bool(settings, "light_en", p.light_en);
    obs_data_set_default_double(settings, "exposure", p.exposure);
    obs_data_set_default_double(settings, "contrast", p.contrast);
    obs_data_set_default_double(settings, "shadows", p.shadows);

    obs_data_set_default_bool(settings, "color_en", p.color_en);
    obs_data_set_default_double(settings, "temperature", p.temperature);
    obs_data_set_default_double(settings, "tint", p.tint);
    obs_data_set_default_double(settings, "vibrance", p.vibrance);
    obs_data_set_default_double(settings, "monochrome", p.monochrome);

    obs_data_set_default_bool(settings, "portrait_en", p.portrait_en);
    obs_data_set_default_double(settings, "skin_smooth", p.skin_smooth);
    obs_data_set_default_double(settings, "sharpen", p.sharpen);
    obs_data_set_default_double(settings, "bg_blur", p.bg_blur);

    obs_data_set_default_bool(settings, "cinema_en", p.cinema_en);
    obs_data_set_default_double(settings, "vignette", p.vignette);
    obs_data_set_default_double(settings, "teal_orange", p.teal_orange);
}

static bool on_video_preset_changed(void* data, obs_properties_t*, obs_property_t*, obs_data_t* settings) {
    auto* f = static_cast<CamMasterData*>(data);
    std::string selected = obs_data_get_string(settings, "preset");
    if (selected == "custom") return false;

    f->is_applying = true;
    for (const auto& p : GetVideoPresets()) {
        if (p.id == selected) {
            apply_video_preset_to_settings(settings, p);
            break;
        }
    }
    cammaster_update(f, settings);
    f->is_applying = false;
    return true;
}

static bool on_slot_changed(void* data, obs_properties_t*, obs_property_t*, obs_data_t* settings) {
    auto* f = static_cast<CamMasterData*>(data);
    if (f->is_applying) return false;
    int idx = (int)obs_data_get_int(settings, "active_slot");
    activate_slot(f, idx, settings);
    return true;
}

static bool on_cam_hotkeys_clicked(obs_properties_t*, obs_property_t*, void*) {
    OpenOBSHotkeysSettings();
    return false;
}

static obs_properties_t* cammaster_properties(void* data) {
    obs_properties_t* props = obs_properties_create();

    // Верхняя панель: Пресет + Сравнение До/После + Хоткеи
    obs_property_t* preset_list = obs_properties_add_list(
        props, "preset", "Цветовой пресет камеры",
        OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING
    );
    for (const auto& p : GetVideoPresets()) {
        obs_property_list_add_string(preset_list, p.name.c_str(), p.id.c_str());
    }
    obs_property_list_add_string(preset_list, "Пользовательский (Custom)", "custom");
    obs_property_set_modified_callback2(preset_list, on_video_preset_changed, data);

    obs_properties_add_bool(props, "compare_original", "👁️ Сравнить «До / После» (Показать оригинал)");
    obs_properties_add_button(props, "btn_cam_hotkeys", "⌨️ Настроить горячие клавиши слотов в OBS", on_cam_hotkeys_clicked);

    // Блок 1: Слоты позиции и геометрия окна (6 программируемых режимов)
    obs_properties_t* grp_slots = obs_properties_create();
    obs_property_t* slot_list = obs_properties_add_list(
        grp_slots, "active_slot", "Активный слот ракурса (автосохранение)",
        OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT
    );
    obs_property_list_add_int(slot_list, "Слот 1: Игра (Круг в углу)", 0);
    obs_property_list_add_int(slot_list, "Слот 2: Общение (Крупное окно)", 1);
    obs_property_list_add_int(slot_list, "Слот 3: Крупный план (Зум)", 2);
    obs_property_list_add_int(slot_list, "Слот 4: Свободный 1", 3);
    obs_property_list_add_int(slot_list, "Слот 5: Свободный 2", 4);
    obs_property_list_add_int(slot_list, "Слот 6: На весь экран", 5);
    obs_property_set_modified_callback2(slot_list, on_slot_changed, data);

    obs_properties_add_bool(grp_slots, "animate_move", "Плавная анимация переезда при смене слота");
    obs_properties_add_float_slider(grp_slots, "pos_x", "Позиция X на экране (px)", -500.0, 2500.0, 1.0);
    obs_properties_add_float_slider(grp_slots, "pos_y", "Позиция Y на экране (px)", -500.0, 1500.0, 1.0);
    obs_properties_add_float_slider(grp_slots, "scale_pct", "Размер окна в сцене (%)", 10.0, 150.0, 0.5);
    obs_properties_add_float_slider(grp_slots, "zoom_pct", "Цифровой зум внутри рамки (%)", 100.0, 250.0, 1.0);
    obs_properties_add_float_slider(grp_slots, "crop_left", "Обрезка слева (%)", 0.0, 45.0, 0.5);
    obs_properties_add_float_slider(grp_slots, "crop_right", "Обрезка справа (%)", 0.0, 45.0, 0.5);
    obs_properties_add_float_slider(grp_slots, "crop_top", "Обрезка сверху (%)", 0.0, 45.0, 0.5);
    obs_properties_add_float_slider(grp_slots, "crop_bottom", "Обрезка снизу (%)", 0.0, 45.0, 0.5);
    obs_properties_add_float_slider(grp_slots, "roundness_pct", "Скругление углов (100% = Круг)", 0.0, 100.0, 1.0);
    obs_properties_add_float_slider(grp_slots, "border_px", "Толщина рамки (px)", 0.0, 25.0, 0.5);
    obs_properties_add_color_alpha(grp_slots, "border_color", "Цвет рамки");
    obs_properties_add_group(props, "grp_slots", "1. Слоты позиции, кадрирование и рамка", OBS_GROUP_NORMAL, grp_slots);

    // Блок 2: Портрет и размытие фона
    obs_properties_t* grp_portrait = obs_properties_create();
    obs_properties_add_bool(grp_portrait, "portrait_en", "Включить портретную обработку");
    obs_properties_add_float_slider(grp_portrait, "skin_smooth", "Сглаживание кожи (Beauty)", 0.0, 1.0, 0.02);
    obs_properties_add_float_slider(grp_portrait, "sharpen", "Резкость деталей (Sharpen)", 0.0, 1.0, 0.02);
    obs_properties_add_float_slider(grp_portrait, "bg_blur", "Портретное размытие фона (без лагов)", 0.0, 1.0, 0.02);
    obs_properties_add_group(props, "grp_portrait", "2. Портрет и размытие фона", OBS_GROUP_NORMAL, grp_portrait);

    // Блок 3: Свет и экспозиция
    obs_properties_t* grp_light = obs_properties_create();
    obs_properties_add_bool(grp_light, "light_en", "Включить коррекцию света");
    obs_properties_add_float_slider(grp_light, "exposure", "Экспозиция / Яркость", -1.0, 1.0, 0.02);
    obs_properties_add_float_slider(grp_light, "contrast", "Контраст", 0.5, 1.5, 0.02);
    obs_properties_add_float_slider(grp_light, "shadows", "Вытягивание теней", -0.5, 0.5, 0.02);
    obs_properties_add_group(props, "grp_light", "3. Свет и экспозиция", OBS_GROUP_NORMAL, grp_light);

    // Блок 4: Цвет и кино-эффекты
    obs_properties_t* grp_color = obs_properties_create();
    obs_properties_add_bool(grp_color, "color_en", "Включить цветокоррекцию");
    obs_properties_add_float_slider(grp_color, "temperature", "Температура (Холод / Тепло)", -1.0, 1.0, 0.02);
    obs_properties_add_float_slider(grp_color, "tint", "Оттенок (Tint)", -1.0, 1.0, 0.02);
    obs_properties_add_float_slider(grp_color, "vibrance", "Насыщенность", 0.0, 2.0, 0.02);
    obs_properties_add_float_slider(grp_color, "monochrome", "Ч/Б режим", 0.0, 1.0, 0.05);
    obs_properties_add_bool(grp_color, "cinema_en", "Включить кино-эффекты");
    obs_properties_add_float_slider(grp_color, "vignette", "Виньетка по краям", 0.0, 1.0, 0.02);
    obs_properties_add_float_slider(grp_color, "teal_orange", "Кино-тонирование (Teal & Orange)", 0.0, 1.0, 0.02);
    obs_properties_add_group(props, "grp_color", "4. Цвет и кино-эффекты", OBS_GROUP_NORMAL, grp_color);

    return props;
}

static void cammaster_video_tick(void* data, float seconds) {
    auto* f = static_cast<CamMasterData*>(data);
    float speed = f->animate_move ? std::clamp(seconds * 12.0f, 0.0f, 1.0f) : 1.0f;

    f->cur_pos_x += (f->target_pos_x - f->cur_pos_x) * speed;
    f->cur_pos_y += (f->target_pos_y - f->cur_pos_y) * speed;
    f->cur_scale += (f->target_scale - f->cur_scale) * speed;
    f->cur_zoom  += (f->target_zoom  - f->cur_zoom)  * speed;
    f->cur_round += (f->target_round - f->cur_round) * speed;
    f->cur_border += (f->target_border - f->cur_border) * speed;

    // Плавно двигаем и масштабируем источник камеры в текущей сцене OBS
    obs_sceneitem_t* item = find_parent_sceneitem(f->context);
    if (item) {
        struct vec2 pos = { f->cur_pos_x, f->cur_pos_y };
        struct vec2 scale = { f->cur_scale / 100.0f, f->cur_scale / 100.0f };
        obs_sceneitem_set_pos(item, &pos);
        obs_sceneitem_set_scale(item, &scale);
    }
}

static void cammaster_video_render(void* data, gs_effect_t*) {
    auto* f = static_cast<CamMasterData*>(data);
    obs_source_t* target = obs_filter_get_target(f->context);
    if (!target || !f->effect) {
        obs_source_skip_video_filter(f->context);
        return;
    }

    uint32_t width = obs_source_get_base_width(target);
    uint32_t height = obs_source_get_base_height(target);
    if (width == 0 || height == 0) {
        obs_source_skip_video_filter(f->context);
        return;
    }

    if (!obs_source_process_filter_begin(f->context, GS_RGBA, OBS_ALLOW_DIRECT_RENDERING)) {
        return;
    }

    struct vec2 res = { (float)width, (float)height };
    struct vec4 crop_vec = {
        f->crop_left / 100.0f,
        f->crop_right / 100.0f,
        f->crop_top / 100.0f,
        f->crop_bottom / 100.0f
    };

    struct vec4 b_col;
    vec4_from_rgba(&b_col, f->border_color);

    gs_effect_set_vec2(gs_effect_get_param_by_name(f->effect, "resolution"), &res);
    gs_effect_set_vec4(gs_effect_get_param_by_name(f->effect, "crop"), &crop_vec);
    gs_effect_set_float(gs_effect_get_param_by_name(f->effect, "zoom"), f->cur_zoom / 100.0f);
    gs_effect_set_float(gs_effect_get_param_by_name(f->effect, "roundness"), f->cur_round / 100.0f);
    gs_effect_set_float(gs_effect_get_param_by_name(f->effect, "border_width"), f->cur_border);
    gs_effect_set_vec4(gs_effect_get_param_by_name(f->effect, "border_color"), &b_col);

    gs_effect_set_float(gs_effect_get_param_by_name(f->effect, "exposure"), f->light_en ? f->exposure : 0.0f);
    gs_effect_set_float(gs_effect_get_param_by_name(f->effect, "contrast"), f->light_en ? f->contrast : 1.0f);
    gs_effect_set_float(gs_effect_get_param_by_name(f->effect, "shadows"), f->light_en ? f->shadows : 0.0f);

    gs_effect_set_float(gs_effect_get_param_by_name(f->effect, "temperature"), f->color_en ? f->temperature : 0.0f);
    gs_effect_set_float(gs_effect_get_param_by_name(f->effect, "tint"), f->color_en ? f->tint : 0.0f);
    gs_effect_set_float(gs_effect_get_param_by_name(f->effect, "vibrance"), f->color_en ? f->vibrance : 1.0f);
    gs_effect_set_float(gs_effect_get_param_by_name(f->effect, "monochrome"), f->color_en ? f->monochrome : 0.0f);

    gs_effect_set_float(gs_effect_get_param_by_name(f->effect, "skin_smooth"), f->portrait_en ? f->skin_smooth : 0.0f);
    gs_effect_set_float(gs_effect_get_param_by_name(f->effect, "sharpen"), f->portrait_en ? f->sharpen : 0.0f);
    gs_effect_set_float(gs_effect_get_param_by_name(f->effect, "bg_blur"), f->portrait_en ? f->bg_blur : 0.0f);

    gs_effect_set_float(gs_effect_get_param_by_name(f->effect, "vignette"), f->cinema_en ? f->vignette : 0.0f);
    gs_effect_set_float(gs_effect_get_param_by_name(f->effect, "teal_orange"), f->cinema_en ? f->teal_orange : 0.0f);
    gs_effect_set_bool(gs_effect_get_param_by_name(f->effect, "bypass"), f->compare_original);

    obs_source_process_filter_end(f->context, f->effect, width, height);
}

void register_cammaster_filter() {
    struct obs_source_info info = {};
    info.id = "stream_studio_cammaster";
    info.type = OBS_SOURCE_TYPE_FILTER;
    info.output_flags = OBS_SOURCE_VIDEO;
    info.get_name = cammaster_get_name;
    info.create = cammaster_create;
    info.destroy = cammaster_destroy;
    info.get_defaults = cammaster_defaults;
    info.get_properties = cammaster_properties;
    info.update = cammaster_update;
    info.video_tick = cammaster_video_tick;
    info.video_render = cammaster_video_render;

    obs_register_source(&info);
}
