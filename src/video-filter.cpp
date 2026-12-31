#include <obs-module.h>
#include <graphics/vec2.h>
#include "video-presets.hpp"
#include "plugin-helpers.hpp"

#include <vector>
#include <string>
#include <cmath>
#include <algorithm>

struct CamMasterData {
    obs_source_t* context = nullptr;
    gs_effect_t* effect = nullptr;

    std::vector<obs_hotkey_id> slot_hotkeys;
    std::vector<CameraSlot> cam_slots;
    int active_slot = 0;

    bool is_applying = false;
    bool compare_original = false;
    std::string preset_id = "stream_natural";

    float cur_pos_x = 1480.0f, target_pos_x = 1480.0f;
    float cur_pos_y = 760.0f,  target_pos_y = 760.0f;
    float cur_scale = 22.0f,   target_scale = 22.0f;
    float cur_zoom  = 100.0f,  target_zoom  = 100.0f;
    float cur_round = 100.0f,  target_round = 100.0f;
    float cur_border = 4.0f,   target_border = 4.0f;

    float crop_left = 0.0f, crop_right = 0.0f, crop_top = 0.0f, crop_bottom = 0.0f;
    uint32_t border_color = 0xFF7C3AED;
    bool animate_move = true;

    bool light_en = true;
    float exposure = 0.05f, contrast = 1.06f, shadows = 0.05f;
    bool color_en = true;
    float temperature = 0.04f, tint = 0.0f, vibrance = 1.12f, monochrome = 0.0f;
    bool portrait_en = true;
    float skin_smooth = 0.15f, sharpen = 0.25f, bg_blur = 0.0f;
    bool cinema_en = false;
    float vignette = 0.0f, teal_orange = 0.0f;
};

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
    for (size_t i = 0; i < f->cam_slots.size(); ++i) {
        std::string prefix = "slot_" + std::to_string(i) + "_";
        const CameraSlot& s = f->cam_slots.at(i);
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
    if (idx < 0 || idx >= (int)f->cam_slots.size()) return;
    f->active_slot = idx;
    const CameraSlot& s = f->cam_slots.at(idx);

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

    int idx = std::clamp((int)obs_data_get_int(settings, "active_slot"), 0, 5);
    f->active_slot = idx;
    CameraSlot& s = f->cam_slots.at(idx);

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
    f->slot_hotkeys.resize(6, OBS_INVALID_HOTKEY_ID);

    obs_enter_graphics();
    char* effect_path = obs_module_file("effects/cammaster.effect");
    f->effect = gs_effect_create_from_file(effect_path, nullptr);
    bfree(effect_path);
    obs_leave_graphics();

    f->cam_slots = {
        {"Слот 1: Игра (Круг в углу)", 1500.0f, 760.0f, 22.0f, 15.0f, 15.0f, 0.0f, 0.0f, 115.0f, 100.0f, 4.0f, 0xFF7C3AED, "stream_natural"},
        {"Слот 2: Общение (Крупное окно)", 360.0f, 140.0f, 62.0f, 0.0f, 0.0f, 0.0f, 0.0f, 100.0f, 18.0f, 3.0f, 0xFF3B82F6, "cinematic_teal"},
        {"Слот 3: Крупный план (Зум)", 460.0f, 180.0f, 52.0f, 10.0f, 10.0f, 5.0f, 5.0f, 145.0f, 25.0f, 3.0f, 0xFF10B981, "studio_portrait"},
        {"Слот 4: Свободный 1", 40.0f, 40.0f, 25.0f, 0.0f, 0.0f, 0.0f, 0.0f, 100.0f, 20.0f, 3.0f, 0xFFF59E0B, "stream_natural"},
        {"Слот 5: Свободный 2", 1400.0f, 40.0f, 25.0f, 0.0f, 0.0f, 0.0f, 0.0f, 100.0f, 20.0f, 3.0f, 0xFFEC4899, "warm_cozy"},
        {"Слот 6: На весь экран", 0.0f, 0.0f, 100.0f, 0.0f, 0.0f, 0.0f, 0.0f, 100.0f, 0.0f, 0.0f, 0xFFFFFFFF, "stream_natural"}
    };

    for (size_t i = 0; i < 6; ++i) {
        std::string prefix = "slot_" + std::to_string(i) + "_";
        if (obs_data_has_user_value(settings, (prefix + "x").c_str())) {
            f->cam_slots.at(i).pos_x = (float)obs_data_get_double(settings, (prefix + "x").c_str());
            f->cam_slots.at(i).pos_y = (float)obs_data_get_double(settings, (prefix + "y").c_str());
            f->cam_slots.at(i).scale_pct = (float)obs_data_get_double(settings, (prefix + "scale").c_str());
            f->cam_slots.at(i).crop_left = (float)obs_data_get_double(settings, (prefix + "crop_l").c_str());
            f->cam_slots.at(i).crop_right = (float)obs_data_get_double(settings, (prefix + "crop_r").c_str());
            f->cam_slots.at(i).crop_top = (float)obs_data_get_double(settings, (prefix + "crop_t").c_str());
            f->cam_slots.at(i).crop_bottom = (float)obs_data_get_double(settings, (prefix + "crop_b").c_str());
            f->cam_slots.at(i).zoom_pct = (float)obs_data_get_double(settings, (prefix + "zoom").c_str());
            f->cam_slots.at(i).roundness_pct = (float)obs_data_get_double(settings, (prefix + "round").c_str());
            f->cam_slots.at(i).border_px = (float)obs_data_get_double(settings, (prefix + "border").c_str());
            f->cam_slots.at(i).border_color = (uint32_t)obs_data_get_int(settings, (prefix + "color").c_str());
            f->cam_slots.at(i).preset_id = obs_data_get_string(settings, (prefix + "preset").c_str());
        }

        std::string hk_id = "CamMaster.Slot" + std::to_string(i + 1);
        std::string hk_desc = "CamMaster: Переключить на Слот " + std::to_string(i + 1);
        f->slot_hotkeys.at(i) = obs_hotkey_register_source(
            source, hk_id.c_str(), hk_desc.c_str(),
            [](void* data, obs_hotkey_id id, obs_hotkey_t*, bool pressed) {
                if (!pressed) return;
                auto* cam = static_cast<CamMasterData*>(data);
                for (size_t k = 0; k < 6; ++k) {
                    if (cam->slot_hotkeys.at(k) == id) {
                        obs_data_t* st = obs_source_get_settings(cam->context);
                        activate_slot(cam, (int)k, st);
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
