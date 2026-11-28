// SPDX-License-Identifier: GPL-3.0-or-later
#include <winixpreview/settingswidget.h>
#include "../inputlimits.h"
#include <winixpreview/settings.h>
#include <KContextualHelpButton>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>
#include <functional>

namespace WinixPreview {
class SettingsWidget::Private {
public:
    QSlider *sizeSlider;
    QComboBox *video;
    QCheckBox *autoplay;
    QCheckBox *background;
    QComboBox *color;
    QCheckBox *excelBackground;
    QLabel *error;
    QColor customColor = Qt::white;
    bool loading = false;
    bool modified = false;
    PreviewOptions savedOptions;
    qint64 savedLimit = DefaultPreviewSizeLimit;
    std::function<void()> updateColorControls;

    PreviewOptions options() const
    {
        auto result = Settings::instance()->options();
        result.videoPreviewMode = static_cast<VideoPreviewMode>(video->currentData().toInt());
        result.mediaAutoPlay = autoplay->isChecked();
        result.imageBackgroundEnabled = background->isChecked();
        result.imageBackgroundColor = color->currentIndex() == 2 ? customColor : QColor(color->currentData().toString());
        result.excelWhiteBackground = excelBackground->isChecked();
        return result;
    }
    qint64 sizeLimit() const
    {
        return PreviewSizeLimits[static_cast<std::size_t>(sizeSlider->value())];
    }
    void load(const PreviewOptions &options, qint64 limit)
    {
        const QScopedValueRollback guard(loading, true);
        sizeSlider->setValue(static_cast<int>(std::ranges::find(PreviewSizeLimits, limit) - PreviewSizeLimits.begin()));
        video->setCurrentIndex(video->findData(static_cast<int>(options.videoPreviewMode)));
        autoplay->setChecked(options.mediaAutoPlay);
        background->setChecked(options.imageBackgroundEnabled);
        excelBackground->setChecked(options.excelWhiteBackground);
        customColor = options.imageBackgroundColor;
        const auto preset = color->findData(customColor.name(QColor::HexRgb));
        color->setCurrentIndex(preset < 0 ? 2 : preset);
        updateColorControls();
    }
};

SettingsWidget::SettingsWidget(QWidget *parent) : QWidget(parent), d(std::make_unique<Private>())
{
    setObjectName(QStringLiteral("winixPreviewSettingsPage"));
    auto settings = Settings::instance();
    settings->reload();
    auto layout = new QVBoxLayout(this);
    auto form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignLeading | Qt::AlignVCenter);
    // Keep future settings consistent: aligned labels and optional contextual help.
    const auto addSetting = [this, form](const QString &title, QWidget *field,
                                const QString &helpText = QString(), QWidget *buddy = nullptr) {
        auto label = new QLabel(title, this);
        auto font = label->font();
        font.setWeight(QFont::DemiBold);
        label->setFont(font);
        label->setBuddy(buddy ? buddy : field);
        if (helpText.isEmpty()) {
            form->addRow(label, field);
            return;
        }
        auto row = new QHBoxLayout;
        row->addWidget(field);
        auto help = new KContextualHelpButton(helpText, field, this);
        help->setObjectName(label->buddy()->objectName() + QStringLiteral("Help"));
        row->addWidget(help);
        row->addStretch();
        form->addRow(label, row);
    };
    auto sizeControls = new QWidget(this);
    auto sizeLayout = new QHBoxLayout(sizeControls);
    sizeLayout->setContentsMargins(0, 0, 0, 0);
    auto sizeSlider = d->sizeSlider = new QSlider(Qt::Horizontal, sizeControls);
    sizeSlider->setObjectName(QStringLiteral("previewSizeLimit"));
    sizeSlider->setAccessibleName(QCoreApplication::translate("WinixPreview::SettingsDialog", "Maximum preview file size"));
    sizeSlider->setRange(0, static_cast<int>(PreviewSizeLimits.size()) - 1);
    sizeSlider->setPageStep(1);
    sizeSlider->setTickPosition(QSlider::TicksBelow);
    sizeSlider->setTickInterval(1);
    sizeSlider->setMinimumWidth(120);
    auto sizeValue = new QLabel(sizeControls);
    sizeValue->setObjectName(QStringLiteral("previewSizeLimitValue"));
    sizeLayout->addWidget(sizeSlider, 1);
    sizeLayout->addWidget(sizeValue);
    const auto showSize = [sizeSlider, sizeValue](int index) {
        const auto size = formatPreviewSize(PreviewSizeLimits[static_cast<std::size_t>(index)]);
        sizeValue->setText(size);
        sizeSlider->setAccessibleDescription(size);
    };
    showSize(sizeSlider->value());
    connect(sizeSlider, &QSlider::valueChanged, this, showSize);
    addSetting(QCoreApplication::translate("WinixPreview::SettingsDialog", "Maximum preview file size"), sizeControls,
        QCoreApplication::translate("WinixPreview::SettingsDialog", "Applies to local and network files. Some formats have lower limits. "
           "Automatic network downloads also have a 128 MiB limit."), sizeSlider);
    auto video = d->video = new QComboBox(this);
    video->setObjectName(QStringLiteral("videoPreviewMode"));
    video->addItem(QCoreApplication::translate("WinixPreview::SettingsDialog", "Single frame"), static_cast<int>(VideoPreviewMode::SingleFrame));
    video->addItem(QCoreApplication::translate("WinixPreview::SettingsDialog", "Frame sequence (scrollable)"), static_cast<int>(VideoPreviewMode::FrameSequence));
    video->addItem(QCoreApplication::translate("WinixPreview::SettingsDialog", "Video playback"), static_cast<int>(VideoPreviewMode::Playback));
    addSetting(QCoreApplication::translate("WinixPreview::SettingsDialog", "Video preview:"), video,
        QCoreApplication::translate("WinixPreview::SettingsDialog", "Single frame shows a cover or a representative frame. Frame sequence shows scrollable samples. Video playback opens a player with sound and a seek bar."));
    auto autoplay = d->autoplay = new QCheckBox(QCoreApplication::translate("WinixPreview::SettingsDialog", "Start on selection"), this);
    autoplay->setObjectName(QStringLiteral("mediaAutoPlay"));
    addSetting(QCoreApplication::translate("WinixPreview::SettingsDialog", "Media autoplay:"), autoplay,
        QCoreApplication::translate("WinixPreview::SettingsDialog", "Start audio files and videos in playback mode as soon as they are selected."));
    auto background = d->background = new QCheckBox(QCoreApplication::translate("WinixPreview::SettingsDialog", "Use a solid color"), this);
    background->setObjectName(QStringLiteral("imageBackgroundEnabled"));
    addSetting(QCoreApplication::translate("WinixPreview::SettingsDialog", "Image background:"), background,
        QCoreApplication::translate("WinixPreview::SettingsDialog", "Show a solid color behind transparent areas in images. When disabled, the application background shows through."));
    auto colorControls = new QWidget(this);
    auto colorLayout = new QHBoxLayout(colorControls);
    colorLayout->setContentsMargins(0, 0, 0, 0);
    auto color = d->color = new QComboBox(colorControls);
    color->setObjectName(QStringLiteral("imageBackgroundColor"));
    color->addItem(QCoreApplication::translate("WinixPreview::SettingsDialog", "White"), QStringLiteral("#ffffff"));
    color->addItem(QCoreApplication::translate("WinixPreview::SettingsDialog", "Black"), QStringLiteral("#000000"));
    color->addItem(QCoreApplication::translate("WinixPreview::SettingsDialog", "Custom…"), QString());
    colorLayout->addWidget(color);
    auto chooseColor = new QPushButton(colorControls);
    chooseColor->setObjectName(QStringLiteral("chooseImageBackgroundColor"));
    chooseColor->setToolTip(QCoreApplication::translate("WinixPreview::SettingsDialog", "Choose a custom background color"));
    colorLayout->addWidget(chooseColor);
    addSetting(QCoreApplication::translate("WinixPreview::SettingsDialog", "Background color:"), colorControls);
    auto excelBackground = d->excelBackground = new QCheckBox(QCoreApplication::translate("WinixPreview::SettingsDialog", "Use a white sheet"), this);
    excelBackground->setObjectName(QStringLiteral("excelWhiteBackground"));
    addSetting(QCoreApplication::translate("WinixPreview::SettingsDialog", "Excel background:"), excelBackground,
        QCoreApplication::translate("WinixPreview::SettingsDialog", "Show unfilled Excel cells on a white sheet and display the workbook's colors. Turn this off to use the application's appearance."));
    layout->addLayout(form);
    const auto updateColorControls = [this, background, colorControls, color, chooseColor] {
        colorControls->setEnabled(background->isChecked());
        chooseColor->setVisible(color->currentIndex() == 2);
        chooseColor->setText(d->customColor.name(QColor::HexRgb));
        QPixmap swatch(20, 20);
        swatch.fill(d->customColor);
        chooseColor->setIcon(QIcon(swatch));
    };
    connect(background, &QCheckBox::toggled, this, updateColorControls);
    connect(color, &QComboBox::currentIndexChanged, this, updateColorControls);
    const auto pickColor = [this, updateColorControls] {
        QPointer<SettingsWidget> page(this);
        QPointer<QColorDialog> picker = new QColorDialog(d->customColor, this);
        picker->setObjectName(QStringLiteral("imageBackgroundColorDialog"));
        picker->setWindowTitle(QCoreApplication::translate("WinixPreview::SettingsDialog", "Image background color"));
        const int result = picker->exec();
        // The host can close its settings page during the nested dialog loop.
        if (!page || !picker) { return; }
        const QColor selected = picker->selectedColor();
        picker->deleteLater();
        if (result == QDialog::Accepted) {
            d->customColor = selected;
            updateColorControls();
            updateModified();
        }
    };
    connect(chooseColor, &QPushButton::clicked, this, pickColor);
    connect(color, &QComboBox::activated, this, [pickColor](int index) {
        if (index == 2) { pickColor(); }
    });
    d->updateColorControls = updateColorControls;
    auto error = d->error = new QLabel(QCoreApplication::translate("WinixPreview::SettingsDialog", "Could not save Winix Preview settings. Check access to your configuration directory."), this);
    error->setWordWrap(true);
    error->setObjectName(QStringLiteral("settingsError"));
    error->hide();
    layout->addWidget(error);
    layout->addStretch();
    const auto changed = [this] { updateModified(); };
    connect(sizeSlider, &QSlider::valueChanged, this, changed);
    connect(video, &QComboBox::currentIndexChanged, this, changed);
    connect(autoplay, &QCheckBox::toggled, this, changed);
    connect(background, &QCheckBox::toggled, this, changed);
    connect(color, &QComboBox::currentIndexChanged, this, changed);
    connect(excelBackground, &QCheckBox::toggled, this, changed);
    reload();
    connect(settings, &Settings::optionsChanged, this, [this] {
        // Keep another window's applied settings current without losing a draft.
        if (!d->modified) { reload(); }
    });
}

SettingsWidget::~SettingsWidget() = default;

void SettingsWidget::reload()
{
    auto settings = Settings::instance();
    d->savedOptions = settings->options();
    d->savedLimit = settings->previewSizeLimit();
    d->load(d->savedOptions, d->savedLimit);
    d->modified = false;
    d->error->hide();
}

void SettingsWidget::updateModified()
{
    if (d->loading) { return; }
    d->modified = d->options() != d->savedOptions || d->sizeLimit() != d->savedLimit;
    d->error->hide();
    Q_EMIT changed();
}

bool SettingsWidget::applySettings()
{
    if (!d->modified) { return true; }
    if (!Settings::instance()->setOptions(d->options(), d->sizeLimit())) {
        d->error->show();
        return false;
    }
    reload();
    return true;
}

void SettingsWidget::restoreDefaults()
{
    d->load(PreviewOptions{}, DefaultPreviewSizeLimit);
    updateModified();
}

bool SettingsWidget::isModified() const
{
    return d->modified;
}
}
