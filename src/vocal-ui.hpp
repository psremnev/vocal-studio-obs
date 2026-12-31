#pragma once

#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QComboBox>
#include <QPushButton>
#include <QCheckBox>
#include <QSlider>
#include <QProgressBar>
#include <QFrame>
#include <QTimer>
#include <QScrollArea>
#include <QStyle>

#include <obs-module.h>
#include <obs-frontend-api.h>
#include <atomic>
#include <cmath>
#include <algorithm>
#include "audio-presets.hpp"
#include "plugin-helpers.hpp"

struct ParamRow {
    QSlider* slider = nullptr;
    QLabel* valLabel = nullptr;
    double scale = 1.0;
    QString suffix;
    int decimals = 0;

    void setValue(double realVal) {
        if (!slider) return;
        slider->blockSignals(true);
        slider->setValue((int)std::round(realVal * scale));
        slider->blockSignals(false);
        updateText(realVal);
    }

    double getValue() const {
        return slider ? (slider->value() / scale) : 0.0;
    }

    void updateText(double realVal) {
        if (!valLabel) return;
        QString num = (decimals > 0)
            ? QString::number(realVal, 'f', decimals)
            : QString::number((int)std::round(realVal));
        if (realVal > 0 && suffix.contains("дБ") && !suffix.contains("-")) {
            num = "+" + num;
        }
        valLabel->setText(num + suffix);
    }
};

class VocalStudioWidget : public QWidget {
    Q_OBJECT
public:
    obs_source_t* filterSource = nullptr;
    std::atomic<float>* peakInPtr = nullptr;
    std::atomic<float>* peakOutPtr = nullptr;
    bool isSyncing = false;

    QComboBox* presetCombo = nullptr;
    QPushButton* bypassBtn = nullptr;
    QPushButton* monitorBtn = nullptr;
    QProgressBar* meterIn = nullptr;
    QProgressBar* meterOut = nullptr;

    QCheckBox* nsEn = nullptr;    ParamRow nsPct;
    QCheckBox* gateEn = nullptr;  ParamRow gateThresh;
    QCheckBox* hpfEn = nullptr;   ParamRow hpfFreq;

    QCheckBox* warmthEn = nullptr; ParamRow warmthPct;
    QCheckBox* eqEn = nullptr;
    ParamRow eqBass;
    ParamRow eqPres;
    ParamRow eqAir;
    QCheckBox* deessEn = nullptr;  ParamRow deessPct;

    QCheckBox* agcEn = nullptr;    ParamRow agcPct;
    QCheckBox* compEn = nullptr;   ParamRow compRatio;
    ParamRow outGain;
    QCheckBox* limEn = nullptr;

    QCheckBox* revEn = nullptr;    ParamRow revMix;
    QComboBox* revTypeCombo = nullptr;

    VocalStudioWidget(obs_source_t* source, std::atomic<float>* pIn, std::atomic<float>* pOut, QWidget* parent = nullptr)
        : QWidget(parent), filterSource(source), peakInPtr(pIn), peakOutPtr(pOut) {

        setMinimumSize(540, 420);
        setStyleSheet(R"(
            VocalStudioWidget, QScrollArea, QWidget#ScrollBody { background-color: #16181f; border: none; }
            QLabel { background: transparent; color: #e2e8f0; font-family: 'Segoe UI', sans-serif; font-size: 12px; }
            QFrame#Card { background-color: #1e212b; border: 1px solid #2d3240; border-radius: 10px; }
            QLabel#CardTitle { background: transparent; font-weight: 700; font-size: 12px; color: #a78bfa; text-transform: uppercase; letter-spacing: 0.5px; padding-bottom: 4px; }
            QComboBox { background-color: #252936; border: 1px solid #3b4254; border-radius: 6px; padding: 5px 10px; color: #f8fafc; font-weight: 600; font-size: 12px; }
            QComboBox:hover { border-color: #7c3aed; }
            QComboBox QAbstractItemView { background-color: #1e212b; color: #f8fafc; selection-background-color: #7c3aed; border: 1px solid #3b4254; }
            QPushButton { background-color: #252936; border: 1px solid #3b4254; border-radius: 6px; padding: 6px 12px; color: #f8fafc; font-weight: 600; font-size: 12px; }
            QPushButton:hover { background-color: #2f3545; border-color: #7c3aed; }
            QPushButton#ActiveBtn { background-color: #7c3aed; border-color: #8b5cf6; color: #ffffff; }
            QPushButton#BypassActive { background-color: #dc2626; border-color: #ef4444; color: #ffffff; }
            QCheckBox { background-color: #16181f; border: 1px solid #262a36; border-radius: 7px; padding: 6px 10px; spacing: 8px; font-weight: 600; color: #f1f5f9; font-family: 'Segoe UI', sans-serif; font-size: 12px; }
            QCheckBox:hover { border-color: #3b4254; }
            QCheckBox::indicator { width: 15px; height: 15px; border-radius: 4px; border: 1px solid #475569; background: #1e212b; }
            QCheckBox::indicator:checked { background: #7c3aed; border-color: #8b5cf6; }
            QSlider { background: transparent; }
            QSlider::groove:horizontal { height: 5px; background: #2d3240; border-radius: 2px; }
            QSlider::sub-page:horizontal { background: #7c3aed; border-radius: 2px; }
            QSlider::handle:horizontal { background: #f8fafc; width: 13px; height: 13px; margin: -4px 0; border-radius: 6px; }
            QProgressBar { background-color: #0f1117; border: 1px solid #2d3240; border-radius: 4px; height: 8px; }
            QProgressBar::chunk { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10b981, stop:0.75 #eab308, stop:1 #ef4444); border-radius: 3px; }
            QScrollBar:vertical, QScrollBar:horizontal { background: #16181f; width: 8px; height: 8px; border-radius: 4px; }
            QScrollBar::handle:vertical, QScrollBar::handle:horizontal { background: #334155; border-radius: 4px; min-height: 24px; min-width: 24px; }
            QScrollBar::handle:vertical:hover, QScrollBar::handle:horizontal:hover { background: #7c3aed; }
            QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical, QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0px; height: 0px; }
        )");
            
        QVBoxLayout* rootLayout = new QVBoxLayout(this);
        rootLayout->setContentsMargins(6, 6, 6, 6);
        rootLayout->setSpacing(0);

        // --- ОБЛАСТЬ ПРОКРУТКИ (включая шапку и карточки) ---
        QScrollArea* scrollArea = new QScrollArea();
        scrollArea->setWidgetResizable(true);
        scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

        QWidget* scrollBody = new QWidget();
        scrollBody->setObjectName("ScrollBody");
        scrollBody->setMinimumWidth(640);
        QVBoxLayout* mainLayout = new QVBoxLayout(scrollBody);
        mainLayout->setContentsMargins(4, 4, 8, 8);
        mainLayout->setSpacing(10);

        // --- ВЕРХНЯЯ ПАНЕЛЬ ---
        QHBoxLayout* topBar = new QHBoxLayout();
        topBar->setSpacing(8);

        QLabel* titleLbl = new QLabel("🎙️ VOCAL STUDIO");
        titleLbl->setStyleSheet("background: transparent; font-weight: 800; font-size: 13px; color: #f8fafc; letter-spacing: 0.5px;");
        topBar->addWidget(titleLbl);

        presetCombo = new QComboBox();
        presetCombo->setMinimumWidth(190);
        for (const auto& p : GetAudioPresets()) {
            presetCombo->addItem(QString::fromStdString(p.name), QString::fromStdString(p.id));
        }
        presetCombo->addItem("Пользовательский (Custom)", "custom");
        topBar->addWidget(presetCombo, 1);

        monitorBtn = new QPushButton("🎧 Мониторинг");
        monitorBtn->setCheckable(true);
        topBar->addWidget(monitorBtn);

        bypassBtn = new QPushButton("Байпас");
        bypassBtn->setCheckable(true);
        topBar->addWidget(bypassBtn);

        mainLayout->addLayout(topBar);

        // --- ЖИВОЙ ИНДИКАТОР СИГНАЛА ---
        QFrame* meterFrame = new QFrame();
        meterFrame->setObjectName("Card");
        QHBoxLayout* meterLay = new QHBoxLayout(meterFrame);
        meterLay->setContentsMargins(12, 8, 12, 8);
        meterLay->setSpacing(10);

        meterLay->addWidget(new QLabel("Вход:"));
        meterIn = new QProgressBar();
        meterIn->setRange(0, 100);
        meterIn->setTextVisible(false);
        meterLay->addWidget(meterIn, 1);

        meterLay->addWidget(new QLabel("Выход:"));
        meterOut = new QProgressBar();
        meterOut->setRange(0, 100);
        meterOut->setTextVisible(false);
        meterLay->addWidget(meterOut, 1);

        mainLayout->addWidget(meterFrame);

        // --- СЕТКА МОДУЛЕЙ 2x2 ---
        QGridLayout* grid = new QGridLayout();
        grid->setSpacing(10);

        auto makeCard = [](const QString& title, QVBoxLayout*& outLay) -> QFrame* {
            QFrame* card = new QFrame();
            card->setObjectName("Card");
            outLay = new QVBoxLayout(card);
            outLay->setContentsMargins(14, 12, 14, 14);
            outLay->setSpacing(8);
            QLabel* lbl = new QLabel(title);
            lbl->setObjectName("CardTitle");
            outLay->addWidget(lbl);
            return card;
        };

        auto addSliderRow = [this](QVBoxLayout* lay, const QString& label, double minV, double maxV, double step, int dec, const QString& suf) -> ParamRow {
            ParamRow r;
            r.scale = 1.0 / step;
            r.suffix = suf;
            r.decimals = dec;

            QHBoxLayout* row = new QHBoxLayout();
            row->setSpacing(8);
            row->setContentsMargins(0, 0, 0, 4);
            QLabel* nameLbl = new QLabel(label);
            nameLbl->setMinimumWidth(118);
            nameLbl->setStyleSheet("background: transparent; color: #94a3b8;");

            r.slider = new QSlider(Qt::Horizontal);
            r.slider->setRange((int)std::round(minV * r.scale), (int)std::round(maxV * r.scale));

            r.valLabel = new QLabel();
            r.valLabel->setMinimumWidth(52);
            r.valLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            r.valLabel->setStyleSheet("background: transparent; font-weight: 600; color: #e2e8f0;");

            connect(r.slider, &QSlider::valueChanged, [this, r]() mutable {
                r.updateText(r.getValue());
                if (!isSyncing) onUserChangedControl();
            });

            row->addWidget(nameLbl);
            row->addWidget(r.slider, 1);
            row->addWidget(r.valLabel);
            lay->addLayout(row);
            return r;
        };

        auto bindCheck = [this](QCheckBox* cb) {
            connect(cb, &QCheckBox::toggled, [this](bool) {
                if (!isSyncing) onUserChangedControl();
            });
        };

        // Карточка 1: Чистота и шум
        QVBoxLayout* c1 = nullptr;
        grid->addWidget(makeCard("1. Чистота и шум", c1), 0, 0);
        nsEn = new QCheckBox("Шумодав (шипение)"); c1->addWidget(nsEn); bindCheck(nsEn);
        nsPct = addSliderRow(c1, "Подавление", 0, 100, 1, 0, "%");
        gateEn = new QCheckBox("Noise Gate (порог тишины)"); c1->addWidget(gateEn); bindCheck(gateEn);
        gateThresh = addSliderRow(c1, "Порог", -80, 0, 0.5, 1, " дБ");
        hpfEn = new QCheckBox("Срез низкого гула (HPF)"); c1->addWidget(hpfEn); bindCheck(hpfEn);
        hpfFreq = addSliderRow(c1, "Частота", 40, 200, 1, 0, " Гц");
        c1->addStretch();

        // Карточка 2: Тембр и характер
        QVBoxLayout* c2 = nullptr;
        grid->addWidget(makeCard("2. Тембр и характер", c2), 0, 1);
        warmthEn = new QCheckBox("Ламповая теплота (Warmth)"); c2->addWidget(warmthEn); bindCheck(warmthEn);
        warmthPct = addSliderRow(c2, "Насыщение", 0, 100, 1, 0, "%");
        eqEn = new QCheckBox("3-полосный Эквалайзер"); c2->addWidget(eqEn); bindCheck(eqEn);
        eqBass = addSliderRow(c2, "Бас (120 Гц)", -12, 12, 0.5, 1, " дБ");
        eqPres = addSliderRow(c2, "Читаемость (3.5k)", -12, 12, 0.5, 1, " дБ");
        eqAir = addSliderRow(c2, "Воздух (10 кГц)", -12, 12, 0.5, 1, " дБ");
        deessEn = new QCheckBox("Де-эссер (смягчение «С/Ц»)"); c2->addWidget(deessEn); bindCheck(deessEn);
        deessPct = addSliderRow(c2, "Сила", 0, 100, 1, 0, "%");

        // Карточка 3: Плотность и громкость
        QVBoxLayout* c3 = nullptr;
        grid->addWidget(makeCard("3. Плотность и громкость", c3), 1, 0);
        agcEn = new QCheckBox("Авто-уровень (Auto-Gain)"); c3->addWidget(agcEn); bindCheck(agcEn);
        agcPct = addSliderRow(c3, "Выравнивание", 0, 100, 1, 0, "%");
        compEn = new QCheckBox("Компрессор (плотность)"); c3->addWidget(compEn); bindCheck(compEn);
        compRatio = addSliderRow(c3, "Сжатие (Ratio)", 1.0, 10.0, 0.1, 1, ":1");
        outGain = addSliderRow(c3, "Громкость (Gain)", -12, 24, 0.5, 1, " дБ");
        limEn = new QCheckBox("Лимитер (защита от пиков -1 дБ)"); c3->addWidget(limEn); bindCheck(limEn);
        c3->addStretch();

        // Карточка 4: Пространство (вокал)
        QVBoxLayout* c4 = nullptr;
        grid->addWidget(makeCard("4. Пространство (Вокал)", c4), 1, 1);
        revEn = new QCheckBox("Студийный ревербератор"); c4->addWidget(revEn); bindCheck(revEn);
        revMix = addSliderRow(c4, "Подмешивание", 0, 50, 1, 0, "%");
        QHBoxLayout* revTypeRow = new QHBoxLayout();
        QLabel* rtLbl = new QLabel("Тип зала:");
        rtLbl->setStyleSheet("background: transparent; color: #94a3b8;");
        revTypeCombo = new QComboBox();
        revTypeCombo->addItem("Теплая комната (Room)", 0);
        revTypeCombo->addItem("Студийный плейт (Plate)", 1);
        revTypeCombo->addItem("Концертный зал (Hall)", 2);
        connect(revTypeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), [this](int) {
            if (!isSyncing) onUserChangedControl();
        });
        revTypeRow->addWidget(rtLbl);
        revTypeRow->addWidget(revTypeCombo, 1);
        c4->addLayout(revTypeRow);
        c4->addStretch();

        mainLayout->addLayout(grid);
        scrollArea->setWidget(scrollBody);
        rootLayout->addWidget(scrollArea, 1);
                // --- СОБЫТИЯ ВЕРХНЕЙ ПАНЕЛИ ---
        connect(presetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), [this](int idx) {
            if (isSyncing) return;
            QString id = presetCombo->itemData(idx).toString();
            if (id == "custom") return;
            for (const auto& p : GetAudioPresets()) {
                if (QString::fromStdString(p.id) == id) {
                    applyPresetToUi(p);
                    saveToObsSettings(id.toStdString());
                    break;
                }
            }
        });

        connect(bypassBtn, &QPushButton::toggled, [this](bool checked) {
            bypassBtn->setObjectName(checked ? "BypassActive" : "");
            bypassBtn->style()->unpolish(bypassBtn);
            bypassBtn->style()->polish(bypassBtn);
            if (!isSyncing) saveToObsSettings(presetCombo->currentData().toString().toStdString());
        });

        connect(monitorBtn, &QPushButton::clicked, [this](bool checked) {
            obs_source_t* parent = obs_filter_get_parent(filterSource);
            if (parent) {
                obs_source_set_monitoring_type(parent, checked ? OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT : OBS_MONITORING_TYPE_NONE);
            }
            updateMonitorButtonVisual();
        });

        // Таймер обновления VU-метра (30 FPS)
        QTimer* meterTimer = new QTimer(this);
        connect(meterTimer, &QTimer::timeout, [this]() {
            if (peakInPtr && peakOutPtr) {
                float pIn = peakInPtr->exchange(0.0f);
                float pOut = peakOutPtr->exchange(0.0f);
                auto toPct = [](float lin) -> int {
                    if (lin < 0.0001f) return 0;
                    float db = 20.0f * std::log10(lin);
                    return std::clamp((int)((db + 60.0f) / 60.0f * 100.0f), 0, 100);
                };
                meterIn->setValue(toPct(pIn));
                meterOut->setValue(toPct(pOut));
            }
            updateMonitorButtonVisual();
        });
        meterTimer->start(33);

        loadFromObsSettings();
    }

    void updateMonitorButtonVisual() {
        obs_source_t* parent = obs_filter_get_parent(filterSource);
        bool active = false;
        if (parent) {
            active = (obs_source_get_monitoring_type(parent) != OBS_MONITORING_TYPE_NONE);
        }
        monitorBtn->blockSignals(true);
        monitorBtn->setChecked(active);
        monitorBtn->setObjectName(active ? "ActiveBtn" : "");
        monitorBtn->style()->unpolish(monitorBtn);
        monitorBtn->style()->polish(monitorBtn);
        monitorBtn->blockSignals(false);
    }

    void applyPresetToUi(const AudioPreset& p) {
        isSyncing = true;
        nsEn->setChecked(p.noise_suppress_en);       nsPct.setValue(p.noise_suppress_pct);
        gateEn->setChecked(p.gate_en);               gateThresh.setValue(p.gate_threshold_db);
        hpfEn->setChecked(p.hpf_en);                 hpfFreq.setValue(p.hpf_freq_hz);
        warmthEn->setChecked(p.warmth_en);           warmthPct.setValue(p.warmth_pct);
        eqEn->setChecked(p.eq_en);                   eqBass.setValue(p.eq_bass_db);
        eqPres.setValue(p.eq_presence_db);           eqAir.setValue(p.eq_air_db);
        deessEn->setChecked(p.deesser_en);           deessPct.setValue(p.deesser_pct);
        agcEn->setChecked(p.autogain_en);            agcPct.setValue(p.autogain_pct);
        compEn->setChecked(p.comp_en);               compRatio.setValue(p.comp_ratio);
        outGain.setValue(p.output_gain_db);          limEn->setChecked(p.limiter_en);
        revEn->setChecked(p.reverb_en);              revMix.setValue(p.reverb_mix_pct);
        revTypeCombo->setCurrentIndex(p.reverb_type);
        isSyncing = false;
    }

    void onUserChangedControl() {
        isSyncing = true;
        int customIdx = presetCombo->findData("custom");
        if (customIdx >= 0) presetCombo->setCurrentIndex(customIdx);
        isSyncing = false;
        saveToObsSettings("custom");
    }

    void loadFromObsSettings() {
        obs_data_t* s = obs_source_get_settings(filterSource);
        if (!s) return;
        isSyncing = true;

        QString pid = QString::fromUtf8(obs_data_get_string(s, "preset"));
        int pIdx = presetCombo->findData(pid);
        if (pIdx >= 0) presetCombo->setCurrentIndex(pIdx);

        bool bp = obs_data_get_bool(s, "bypass_all");
        bypassBtn->setChecked(bp);
        bypassBtn->setObjectName(bp ? "BypassActive" : "");

        nsEn->setChecked(obs_data_get_bool(s, "noise_suppress_en"));
        nsPct.setValue(obs_data_get_double(s, "noise_suppress_pct"));
        gateEn->setChecked(obs_data_get_bool(s, "gate_en"));
        gateThresh.setValue(obs_data_get_double(s, "gate_threshold_db"));
        hpfEn->setChecked(obs_data_get_bool(s, "hpf_en"));
        hpfFreq.setValue(obs_data_get_double(s, "hpf_freq_hz"));

        warmthEn->setChecked(obs_data_get_bool(s, "warmth_en"));
        warmthPct.setValue(obs_data_get_double(s, "warmth_pct"));
        eqEn->setChecked(obs_data_get_bool(s, "eq_en"));
        eqBass.setValue(obs_data_get_double(s, "eq_bass_db"));
        eqPres.setValue(obs_data_get_double(s, "eq_presence_db"));
        eqAir.setValue(obs_data_get_double(s, "eq_air_db"));
        deessEn->setChecked(obs_data_get_bool(s, "deesser_en"));
        deessPct.setValue(obs_data_get_double(s, "deesser_pct"));

        agcEn->setChecked(obs_data_get_bool(s, "autogain_en"));
        agcPct.setValue(obs_data_get_double(s, "autogain_pct"));
        compEn->setChecked(obs_data_get_bool(s, "comp_en"));
        compRatio.setValue(obs_data_get_double(s, "comp_ratio"));
        outGain.setValue(obs_data_get_double(s, "output_gain_db"));
        limEn->setChecked(obs_data_get_bool(s, "limiter_en"));

        revEn->setChecked(obs_data_get_bool(s, "reverb_en"));
        revMix.setValue(obs_data_get_double(s, "reverb_mix_pct"));
        revTypeCombo->setCurrentIndex((int)obs_data_get_int(s, "reverb_type"));

        isSyncing = false;
        obs_data_release(s);
        updateMonitorButtonVisual();
    }

    void saveToObsSettings(const std::string& presetId) {
        obs_data_t* s = obs_source_get_settings(filterSource);
        if (!s) return;

        obs_data_set_string(s, "preset", presetId.c_str());
        obs_data_set_bool(s, "bypass_all", bypassBtn->isChecked());

        obs_data_set_bool(s, "noise_suppress_en", nsEn->isChecked());
        obs_data_set_double(s, "noise_suppress_pct", nsPct.getValue());
        obs_data_set_bool(s, "gate_en", gateEn->isChecked());
        obs_data_set_double(s, "gate_threshold_db", gateThresh.getValue());
        obs_data_set_bool(s, "hpf_en", hpfEn->isChecked());
        obs_data_set_double(s, "hpf_freq_hz", hpfFreq.getValue());

        obs_data_set_bool(s, "warmth_en", warmthEn->isChecked());
        obs_data_set_double(s, "warmth_pct", warmthPct.getValue());
        obs_data_set_bool(s, "eq_en", eqEn->isChecked());
        obs_data_set_double(s, "eq_bass_db", eqBass.getValue());
        obs_data_set_double(s, "eq_presence_db", eqPres.getValue());
        obs_data_set_double(s, "eq_air_db", eqAir.getValue());
        obs_data_set_bool(s, "deesser_en", deessEn->isChecked());
        obs_data_set_double(s, "deesser_pct", deessPct.getValue());

        obs_data_set_bool(s, "autogain_en", agcEn->isChecked());
        obs_data_set_double(s, "autogain_pct", agcPct.getValue());
        obs_data_set_bool(s, "comp_en", compEn->isChecked());
        obs_data_set_double(s, "comp_ratio", compRatio.getValue());
        obs_data_set_double(s, "output_gain_db", outGain.getValue());
        obs_data_set_bool(s, "limiter_en", limEn->isChecked());

        obs_data_set_bool(s, "reverb_en", revEn->isChecked());
        obs_data_set_double(s, "reverb_mix_pct", revMix.getValue());
        obs_data_set_int(s, "reverb_type", revTypeCombo->currentIndex());

        obs_source_update(filterSource, s);
        obs_data_release(s);
    }
};
