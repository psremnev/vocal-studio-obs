#include <obs-module.h>
#include "audio-presets.hpp"
#include "dsp-engine.hpp"
#include "plugin-helpers.hpp"

#include <array>
#include <string>

struct VocalMasterData {
    obs_source_t* context = nullptr;
    uint32_t sample_rate = 48000;
    size_t channels = 2;
    std::array<VocalDspChannel, 8> dsp;

    obs_hotkey_id monitor_hotkey = OBS_INVALID_HOTKEY_ID;
    bool is_applying_preset = false;

    // Текущие параметры
    std::string preset_id = "stream_podcast";
    bool bypass_all = false;

    bool noise_suppress_en = true;
    float noise_suppress_pct = 30.0f;
    bool gate_en = true;
    float gate_threshold_db = -45.0f;
    bool hpf_en = true;
    float hpf_freq_hz = 85.0f;

    bool warmth_en = true;
    float warmth_pct = 30.0f;
    bool eq_en = true;
    float eq_bass_db = 2.5f;
    float eq_presence_db = 2.0f;
    float eq_air_db = 1.5f;
    bool deesser_en = true;
    float deesser_pct = 30.0f;

    bool autogain_en = true;
    float autogain_pct = 35.0f;
    bool comp_en = true;
    float comp_ratio = 4.0f;
    float output_gain_db = 3.5f;
    bool limiter_en = true;

    bool reverb_en = false;
    float reverb_mix_pct = 0.0f;
    int reverb_type = 0;
};

static void apply_preset_to_settings(obs_data_t* settings, const AudioPreset& p) {
    obs_data_set_bool(settings, "noise_suppress_en", p.noise_suppress_en);
    obs_data_set_double(settings, "noise_suppress_pct", p.noise_suppress_pct);
    obs_data_set_bool(settings, "gate_en", p.gate_en);
    obs_data_set_double(settings, "gate_threshold_db", p.gate_threshold_db);
    obs_data_set_bool(settings, "hpf_en", p.hpf_en);
    obs_data_set_double(settings, "hpf_freq_hz", p.hpf_freq_hz);

    obs_data_set_bool(settings, "warmth_en", p.warmth_en);
    obs_data_set_double(settings, "warmth_pct", p.warmth_pct);
    obs_data_set_bool(settings, "eq_en", p.eq_en);
    obs_data_set_double(settings, "eq_bass_db", p.eq_bass_db);
    obs_data_set_double(settings, "eq_presence_db", p.eq_presence_db);
    obs_data_set_double(settings, "eq_air_db", p.eq_air_db);
    obs_data_set_bool(settings, "deesser_en", p.deesser_en);
    obs_data_set_double(settings, "deesser_pct", p.deesser_pct);

    obs_data_set_bool(settings, "autogain_en", p.autogain_en);
    obs_data_set_double(settings, "autogain_pct", p.autogain_pct);
    obs_data_set_bool(settings, "comp_en", p.comp_en);
    obs_data_set_double(settings, "comp_ratio", p.comp_ratio);
    obs_data_set_double(settings, "output_gain_db", p.output_gain_db);
    obs_data_set_bool(settings, "limiter_en", p.limiter_en);

    obs_data_set_bool(settings, "reverb_en", p.reverb_en);
    obs_data_set_double(settings, "reverb_mix_pct", p.reverb_mix_pct);
    obs_data_set_int(settings, "reverb_type", p.reverb_type);
}

static void toggle_source_monitoring(obs_source_t* filter_source) {
    obs_source_t* parent = obs_filter_get_parent(filter_source);
    if (!parent) return;

    enum obs_monitoring_type current = obs_source_get_monitoring_type(parent);
    if (current == OBS_MONITORING_TYPE_NONE) {
        obs_source_set_monitoring_type(parent, OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT);
    } else {
        obs_source_set_monitoring_type(parent, OBS_MONITORING_TYPE_NONE);
    }
}

static void on_monitor_hotkey(void* data, obs_hotkey_id, obs_hotkey_t*, bool pressed) {
    if (!pressed) return;
    auto* filter = static_cast<VocalMasterData*>(data);
    toggle_source_monitoring(filter->context);
}

static const char* vocalmaster_get_name(void*) {
    return "VocalMaster Pro (Голос и Пресеты)";
}

static void vocalmaster_update(void* data, obs_data_t* settings) {
    auto* f = static_cast<VocalMasterData*>(data);

    f->preset_id = obs_data_get_string(settings, "preset");
    f->bypass_all = obs_data_get_bool(settings, "bypass_all");

    f->noise_suppress_en = obs_data_get_bool(settings, "noise_suppress_en");
    f->noise_suppress_pct = (float)obs_data_get_double(settings, "noise_suppress_pct");
    f->gate_en = obs_data_get_bool(settings, "gate_en");
    f->gate_threshold_db = (float)obs_data_get_double(settings, "gate_threshold_db");
    f->hpf_en = obs_data_get_bool(settings, "hpf_en");
    f->hpf_freq_hz = (float)obs_data_get_double(settings, "hpf_freq_hz");

    f->warmth_en = obs_data_get_bool(settings, "warmth_en");
    f->warmth_pct = (float)obs_data_get_double(settings, "warmth_pct");
    f->eq_en = obs_data_get_bool(settings, "eq_en");
    f->eq_bass_db = (float)obs_data_get_double(settings, "eq_bass_db");
    f->eq_presence_db = (float)obs_data_get_double(settings, "eq_presence_db");
    f->eq_air_db = (float)obs_data_get_double(settings, "eq_air_db");
    f->deesser_en = obs_data_get_bool(settings, "deesser_en");
    f->deesser_pct = (float)obs_data_get_double(settings, "deesser_pct");

    f->autogain_en = obs_data_get_bool(settings, "autogain_en");
    f->autogain_pct = (float)obs_data_get_double(settings, "autogain_pct");
    f->comp_en = obs_data_get_bool(settings, "comp_en");
    f->comp_ratio = (float)obs_data_get_double(settings, "comp_ratio");
    f->output_gain_db = (float)obs_data_get_double(settings, "output_gain_db");
    f->limiter_en = obs_data_get_bool(settings, "limiter_en");

    f->reverb_en = obs_data_get_bool(settings, "reverb_en");
    f->reverb_mix_pct = (float)obs_data_get_double(settings, "reverb_mix_pct");
    f->reverb_type = (int)obs_data_get_int(settings, "reverb_type");

    const struct audio_output_info* aoi = audio_output_get_info(obs_get_audio());
    if (aoi) {
        f->sample_rate = aoi->samples_per_sec;
        f->channels = get_audio_channels(aoi->speakers);
    }

    for (auto& ch : f->dsp) {
        ch.updateFilters((float)f->sample_rate, f->hpf_freq_hz, f->eq_bass_db,
                         f->eq_presence_db, f->eq_air_db, f->reverb_type);
    }
}

static void* vocalmaster_create(obs_data_t* settings, obs_source_t* source) {
    auto* f = new VocalMasterData();
    f->context = source;

    f->monitor_hotkey = obs_hotkey_register_source(
        source,
        "VocalMaster.ToggleMonitor",
        "VocalMaster: Вкл/Выкл прослушивание (Мониторинг)",
        on_monitor_hotkey,
        f
    );

    vocalmaster_update(f, settings);
    return f;
}

static void vocalmaster_destroy(void* data) {
    auto* f = static_cast<VocalMasterData*>(data);
    if (f->monitor_hotkey != OBS_INVALID_HOTKEY_ID) {
        obs_hotkey_unregister(f->monitor_hotkey);
    }
    delete f;
}

static void vocalmaster_defaults(obs_data_t* settings) {
    obs_data_set_default_string(settings, "preset", "stream_podcast");
    obs_data_set_default_bool(settings, "bypass_all", false);

    const auto& p = GetAudioPresets()[0];
    obs_data_set_default_bool(settings, "noise_suppress_en", p.noise_suppress_en);
    obs_data_set_default_double(settings, "noise_suppress_pct", p.noise_suppress_pct);
    obs_data_set_default_bool(settings, "gate_en", p.gate_en);
    obs_data_set_default_double(settings, "gate_threshold_db", p.gate_threshold_db);
    obs_data_set_default_bool(settings, "hpf_en", p.hpf_en);
    obs_data_set_default_double(settings, "hpf_freq_hz", p.hpf_freq_hz);

    obs_data_set_default_bool(settings, "warmth_en", p.warmth_en);
    obs_data_set_default_double(settings, "warmth_pct", p.warmth_pct);
    obs_data_set_bool(settings, "eq_en", p.eq_en);
    obs_data_set_default_double(settings, "eq_bass_db", p.eq_bass_db);
    obs_data_set_default_double(settings, "eq_presence_db", p.eq_presence_db);
    obs_data_set_default_double(settings, "eq_air_db", p.eq_air_db);
    obs_data_set_default_bool(settings, "deesser_en", p.deesser_en);
    obs_data_set_default_double(settings, "deesser_pct", p.deesser_pct);

    obs_data_set_default_bool(settings, "autogain_en", p.autogain_en);
    obs_data_set_default_double(settings, "autogain_pct", p.autogain_pct);
    obs_data_set_default_bool(settings, "comp_en", p.comp_en);
    obs_data_set_default_double(settings, "comp_ratio", p.comp_ratio);
    obs_data_set_default_double(settings, "output_gain_db", p.output_gain_db);
    obs_data_set_default_bool(settings, "limiter_en", p.limiter_en);

    obs_data_set_default_bool(settings, "reverb_en", p.reverb_en);
    obs_data_set_default_double(settings, "reverb_mix_pct", p.reverb_mix_pct);
    obs_data_set_default_int(settings, "reverb_type", p.reverb_type);
}

static bool on_preset_changed(void* data, obs_properties_t*, obs_property_t*, obs_data_t* settings) {
    auto* f = static_cast<VocalMasterData*>(data);
    std::string selected = obs_data_get_string(settings, "preset");
    if (selected == "custom") return false;

    f->is_applying_preset = true;
    for (const auto& p : GetAudioPresets()) {
        if (p.id == selected) {
            apply_preset_to_settings(settings, p);
            break;
        }
    }
    vocalmaster_update(f, settings);
    f->is_applying_preset = false;
    return true;
}

static bool on_param_modified(void* data, obs_properties_t*, obs_property_t*, obs_data_t* settings) {
    auto* f = static_cast<VocalMasterData*>(data);
    if (f->is_applying_preset) return false;

    if (std::string(obs_data_get_string(settings, "preset")) != "custom") {
        obs_data_set_string(settings, "preset", "custom");
        return true;
    }
    return false;
}

static bool on_monitor_btn_clicked(obs_properties_t*, obs_property_t*, void* data) {
    auto* f = static_cast<VocalMasterData*>(data);
    toggle_source_monitoring(f->context);
    return true;
}

static bool on_hotkeys_btn_clicked(obs_properties_t*, obs_property_t*, void*) {
    OpenOBSHotkeysSettings();
    return false;
}

static obs_properties_t* vocalmaster_properties(void* data) {
    obs_properties_t* props = obs_properties_create();

    // Верхняя панель: Пресет + Мониторинг + Хоткеи
    obs_property_t* preset_list = obs_properties_add_list(
        props, "preset", "Пресет обработки",
        OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING
    );
    for (const auto& p : GetAudioPresets()) {
        obs_property_list_add_string(preset_list, p.name.c_str(), p.id.c_str());
    }
    obs_property_list_add_string(preset_list, "Пользовательский (Custom)", "custom");
    obs_property_set_modified_callback2(preset_list, on_preset_changed, data);

    obs_properties_add_bool(props, "bypass_all", "Байпас (Временно отключить обработку)");
    obs_properties_add_button(props, "btn_monitor", "🎧 Вкл / Выкл прослушивание в наушниках (Мониторинг)", on_monitor_btn_clicked);
    obs_properties_add_button(props, "btn_hotkeys", "⌨️ Настроить горячие клавиши в OBS", on_hotkeys_btn_clicked);

    // Блок 1: Чистота и защита от шума
    obs_properties_t* grp_clean = obs_properties_create();
    obs_properties_add_bool(grp_clean, "noise_suppress_en", "Включить шумодав");
    obs_properties_add_float_slider(grp_clean, "noise_suppress_pct", "Подавление шума (%)", 0.0, 100.0, 1.0);
    obs_properties_add_bool(grp_clean, "gate_en", "Включить порог тишины (Noise Gate)");
    obs_properties_add_float_slider(grp_clean, "gate_threshold_db", "Порог гейта (дБ)", -80.0, 0.0, 0.5);
    obs_properties_add_bool(grp_clean, "hpf_en", "Включить срез низкого гула (HPF)");
    obs_properties_add_float_slider(grp_clean, "hpf_freq_hz", "Частота среза (Гц)", 40.0, 200.0, 1.0);
    obs_properties_add_group(props, "grp_clean", "1. Чистота и защита от шума", OBS_GROUP_NORMAL, grp_clean);

    // Блок 2: Тембр и характер
    obs_properties_t* grp_tone = obs_properties_create();
    obs_properties_add_bool(grp_tone, "warmth_en", "Включить ламповую теплоту (Warmth)");
    obs_properties_add_float_slider(grp_tone, "warmth_pct", "Насыщение (%)", 0.0, 100.0, 1.0);
    obs_properties_add_bool(grp_tone, "eq_en", "Включить эквалайзер");
    obs_properties_add_float_slider(grp_tone, "eq_bass_db", "Бас / Теплота 120 Гц (дБ)", -12.0, 12.0, 0.5);
    obs_properties_add_float_slider(grp_tone, "eq_presence_db", "Читаемость 3.5 кГц (дБ)", -12.0, 12.0, 0.5);
    obs_properties_add_float_slider(grp_tone, "eq_air_db", "Воздух / Яркость 10 кГц (дБ)", -12.0, 12.0, 0.5);
    obs_properties_add_bool(grp_tone, "deesser_en", "Включить Де-эссер (смягчение «С/Ц»)");
    obs_properties_add_float_slider(grp_tone, "deesser_pct", "Сила де-эссера (%)", 0.0, 100.0, 1.0);
    obs_properties_add_group(props, "grp_tone", "2. Тембр и характер голоса", OBS_GROUP_NORMAL, grp_tone);

    // Блок 3: Плотность и громкость
    obs_properties_t* grp_dyn = obs_properties_create();
    obs_properties_add_bool(grp_dyn, "autogain_en", "Включить авто-уровень (Auto-Gain)");
    obs_properties_add_float_slider(grp_dyn, "autogain_pct", "Сила выравнивания (%)", 0.0, 100.0, 1.0);
    obs_properties_add_bool(grp_dyn, "comp_en", "Включить компрессор");
    obs_properties_add_float_slider(grp_dyn, "comp_ratio", "Степень сжатия (Ratio : 1)", 1.0, 10.0, 0.1);
    obs_properties_add_float_slider(grp_dyn, "output_gain_db", "Выходная громкость (дБ)", -12.0, 24.0, 0.5);
    obs_properties_add_bool(grp_dyn, "limiter_en", "Лимитер (Защита от перегруза -1.0 дБ)");
    obs_properties_add_group(props, "grp_dyn", "3. Плотность и громкость", OBS_GROUP_NORMAL, grp_dyn);

    // Блок 4: Пространство (для вокала)
    obs_properties_t* grp_space = obs_properties_create();
    obs_properties_add_bool(grp_space, "reverb_en", "Включить студийный реверб");
    obs_properties_add_float_slider(grp_space, "reverb_mix_pct", "Подмешивание (Mix %)", 0.0, 50.0, 1.0);
    obs_property_t* rev_type = obs_properties_add_list(
        grp_space, "reverb_type", "Тип пространства",
        OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT
    );
    obs_property_list_add_int(rev_type, "Теплая комната (Room)", 0);
    obs_property_list_add_int(rev_type, "Студийный плейт (Plate)", 1);
    obs_property_list_add_int(rev_type, "Концертный зал (Hall)", 2);
    obs_properties_add_group(props, "grp_space", "4. Пространство (Для вокала)", OBS_GROUP_NORMAL, grp_space);

    // Подписываем все параметры на автопереключение пресета в Custom при ручной правке
    const char* tracked_props[] = {
        "noise_suppress_en", "noise_suppress_pct", "gate_en", "gate_threshold_db",
        "hpf_en", "hpf_freq_hz", "warmth_en", "warmth_pct", "eq_en",
        "eq_bass_db", "eq_presence_db", "eq_air_db", "deesser_en", "deesser_pct",
        "autogain_en", "autogain_pct", "comp_en", "comp_ratio", "output_gain_db",
        "limiter_en", "reverb_en", "reverb_mix_pct", "reverb_type"
    };
    for (const char* name : tracked_props) {
        obs_property_t* p = obs_properties_get(props, name);
        if (p) obs_property_set_modified_callback2(p, on_param_modified, data);
    }

    return props;
}

static struct obs_audio_data* vocalmaster_filter_audio(void* data, struct obs_audio_data* audio) {
    auto* f = static_cast<VocalMasterData*>(data);
    if (!audio || f->bypass_all) return audio;

    size_t ch_count = std::min(f->channels, f->dsp.size());
    float sr = (float)f->sample_rate;

    for (size_t c = 0; c < ch_count; ++c) {
        float* samples = reinterpret_cast<float*>(audio->data[c]);
        if (!samples) continue;

        for (uint32_t i = 0; i < audio->frames; ++i) {
            samples[i] = f->dsp[c].processSample(
                samples[i], sr,
                f->noise_suppress_en, f->noise_suppress_pct,
                f->gate_en, f->gate_threshold_db,
                f->hpf_en,
                f->warmth_en, f->warmth_pct,
                f->eq_en,
                f->deesser_en, f->deesser_pct,
                f->autogain_en, f->autogain_pct,
                f->comp_en, f->comp_ratio,
                f->output_gain_db, f->limiter_en,
                f->reverb_en, f->reverb_mix_pct
            );
        }
    }
    return audio;
}

void register_vocalmaster_filter() {
    struct obs_source_info info = {};
    info.id = "stream_studio_vocalmaster";
    info.type = OBS_SOURCE_TYPE_FILTER;
    info.output_flags = OBS_SOURCE_AUDIO;
    info.get_name = vocalmaster_get_name;
    info.create = vocalmaster_create;
    info.destroy = vocalmaster_destroy;
    info.get_defaults = vocalmaster_defaults;
    info.get_properties = vocalmaster_properties;
    info.update = vocalmaster_update;
    info.filter_audio = vocalmaster_filter_audio;

    obs_register_source(&info);
}
