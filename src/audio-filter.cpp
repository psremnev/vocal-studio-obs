#include <obs-module.h>
#include "audio-presets.hpp"
#include "dsp-engine.hpp"
#include "vocal-ui.hpp"

#include <vector>
#include <string>
#include <atomic>
#include <cmath>
#include <algorithm>

struct VocalMasterData {
    obs_source_t* context = nullptr;
    uint32_t sample_rate = 48000;
    size_t channels = 2;
    std::vector<VocalDspChannel> dsp;

    std::atomic<float> peak_in{0.0f};
    std::atomic<float> peak_out{0.0f};

    obs_hotkey_id monitor_hotkey = OBS_INVALID_HOTKEY_ID;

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
    return "Vocal Studio";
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

    if (f->dsp.size() < 8) {
        f->dsp.resize(8);
    }
    for (auto& ch : f->dsp) {
        ch.updateFilters((float)f->sample_rate, f->hpf_freq_hz, f->eq_bass_db,
                         f->eq_presence_db, f->eq_air_db, f->reverb_type);
    }
}
static void* vocalmaster_create(obs_data_t* settings, obs_source_t* source) {
    auto* f = new VocalMasterData();
    f->context = source;
    f->dsp.resize(8);

    f->monitor_hotkey = obs_hotkey_register_source(
        source,
        "VocalStudio.ToggleMonitor",
        "Vocal Studio: Вкл/Выкл прослушивание (Мониторинг)",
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
    obs_data_set_default_bool(settings, "eq_en", p.eq_en);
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

static obs_properties_t* vocalmaster_properties(void* data) {
    auto* f = static_cast<VocalMasterData*>(data);
    obs_properties_t* props = obs_properties_create();

    // Создаём маркерное поле в OBSPropertiesView и заменяем содержимое контейнера на наш красивый Qt-виджет
    obs_properties_add_text(props, "vocal_studio_marker", "VocalStudioUI", OBS_TEXT_INFO);

    QTimer::singleShot(30, [f]() {
        QMainWindow* mainWin = static_cast<QMainWindow*>(obs_frontend_get_main_window());
        if (!mainWin) return;

        for (QLabel* lbl : mainWin->findChildren<QLabel*>()) {
            if (lbl->text() == "VocalStudioUI") {
                QWidget* scrollContent = lbl->parentWidget();
                if (scrollContent && scrollContent->layout()) {
                    // Очищаем стандартную форму OBS
                    QLayout* lay = scrollContent->layout();
                    while (QLayoutItem* item = lay->takeAt(0)) {
                        if (item->widget()) item->widget()->deleteLater();
                        delete item;
                    }
                    // Вставляем наш кастомный UI в стиле макета
                    auto* ui = new VocalStudioWidget(f->context, &f->peak_in, &f->peak_out, scrollContent);
                    lay->addWidget(ui);
                }
                break;
            }
        }
    });

    return props;
}

static struct obs_audio_data* vocalmaster_filter_audio(void* data, struct obs_audio_data* audio) {
    auto* f = static_cast<VocalMasterData*>(data);
    if (!audio) return audio;

    size_t ch_count = std::min(f->channels, f->dsp.size());
    float sr = (float)f->sample_rate;
    float max_in = 0.0f;
    float max_out = 0.0f;

    for (size_t c = 0; c < ch_count; ++c) {
        float* samples = reinterpret_cast<float*>(audio->data[c]);
        if (!samples) continue;

        for (uint32_t i = 0; i < audio->frames; ++i) {
            float s_in = samples[i];
            max_in = std::max(max_in, std::fabs(s_in));

            float s_out = s_in;
            if (!f->bypass_all) {
                s_out = f->dsp.at(c).processSample(
                    s_in, sr,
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
                samples[i] = s_out;
            }
            max_out = std::max(max_out, std::fabs(s_out));
        }
    }

    float prev_in = f->peak_in.load();
    while (max_in > prev_in && !f->peak_in.compare_exchange_weak(prev_in, max_in)) {}

    float prev_out = f->peak_out.load();
    while (max_out > prev_out && !f->peak_out.compare_exchange_weak(prev_out, max_out)) {}

    return audio;
}

void register_vocalmaster_filter() {
    struct obs_source_info info = {};
    info.id = "vocal_studio_filter";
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
