// SPDX-License-Identifier: GPL-3.0-or-later
#include <winixpreview/settings.h>
#include "../src/inputlimits.h"
#include <QFile>
#include <QSaveFile>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace WinixPreview;
class SettingsTest : public QObject {
    Q_OBJECT
    QTemporaryDir m_directory;
private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_directory.isValid());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_directory.path());
    }
    void optionValidation()
    {
        QCOMPARE(PreviewOptions{}.videoPreviewMode, VideoPreviewMode::Playback);
        QVERIFY(!PreviewOptions{}.mediaAutoPlay);
        QVERIFY(!PreviewOptions{}.imageBackgroundEnabled);
        QVERIFY(PreviewOptions{}.excelWhiteBackground);
        QVERIFY(PreviewOptions::fromJson({})->excelWhiteBackground);
        QCOMPARE(PreviewOptions{}.imageBackgroundColor, QColor(Qt::white));
        QCOMPARE(PreviewOptions::fromJson({})->videoPreviewMode, VideoPreviewMode::FrameSequence);
        for (const auto mode : {VideoPreviewMode::SingleFrame, VideoPreviewMode::FrameSequence, VideoPreviewMode::Playback}) {
            PreviewOptions options{mode};
            QCOMPARE(PreviewOptions::fromJson(options.toJson())->videoPreviewMode, mode);
        }
        QVERIFY(!PreviewOptions::fromJson({{"videoPreviewMode", "invalid"}}));
        QVERIFY(!PreviewOptions::fromJson({{"videoPreviewMode", 42}}));
        QVERIFY(!PreviewOptions::fromJson({{"videoPreviewMode", QJsonValue::Null}}));
        QVERIFY(PreviewOptions::fromJson({{"futureOption", true}}));
        PreviewOptions custom;
        custom.videoPreviewMode = VideoPreviewMode::SingleFrame;
        custom.imageBackgroundEnabled = true;
        custom.imageBackgroundColor = QColor(QStringLiteral("#336699"));
        custom.mediaAutoPlay = true;
        custom.excelWhiteBackground = false;
        QVERIFY(*PreviewOptions::fromJson(custom.toJson()) == custom);
        for (const auto &value : {QJsonValue("true"), QJsonValue(1), QJsonValue(QJsonValue::Null)}) {
            QVERIFY(!PreviewOptions::fromJson({{"imageBackgroundEnabled", value}}));
            QVERIFY(!PreviewOptions::fromJson({{"mediaAutoPlay", value}}));
            QVERIFY(!PreviewOptions::fromJson({{"excelWhiteBackground", value}}));
        }
        for (const auto &value : {QJsonValue("white"), QJsonValue("#fff"), QJsonValue("#00ffffff"),
                 QJsonValue("#gggggg"), QJsonValue(42), QJsonValue(QJsonValue::Null)}) {
            QVERIFY(!PreviewOptions::fromJson({{"imageBackgroundColor", value}}));
        }
    }
    void thumbnailPolicyValidation()
    {
        for (const auto provider : {VideoFrameSelection::ExactPosition, VideoFrameSelection::FFmpegThumbs, VideoFrameSelection::Totem}) {
            const VideoThumbnailPolicy policy{provider, 35};
            QVERIFY(VideoThumbnailPolicy::fromJson(policy.toJson()).value() == policy);
        }
        QVERIFY(VideoThumbnailPolicy::fromJson({}));
        QVERIFY(!VideoThumbnailPolicy::fromJson({{"provider", "external-command"}}));
        QVERIFY(!VideoThumbnailPolicy::fromJson({{"provider", 5}}));
        for (const auto value : {QJsonValue(-1), QJsonValue(96), QJsonValue(20.5), QJsonValue("20"), QJsonValue(QJsonValue::Null)}) {
            QVERIFY(!VideoThumbnailPolicy::fromJson({{"seekPercentage", value}}));
        }
    }
    void hostIndependentStorage()
    {
        auto settings = Settings::instance();
        QSignalSpy changed(settings, &Settings::optionsChanged);
        QCoreApplication::setApplicationName(QStringLiteral("first-file-manager"));
        QVERIFY(settings->setOptions({VideoPreviewMode::SingleFrame}));
        QCOMPARE(changed.size(), 1);
        QCoreApplication::setApplicationName(QStringLiteral("another-file-manager"));
        QSettings stored(QSettings::IniFormat, QSettings::UserScope, "Winix", "Preview");
        QCOMPARE(stored.value("video/previewMode").toString(), QStringLiteral("single-frame"));
        stored.setValue("future/preserveMe", 17);
        stored.sync();
        QVERIFY(settings->setOptions({VideoPreviewMode::FrameSequence}));
        stored.sync();
        QCOMPARE(stored.value("future/preserveMe").toInt(), 17);
        QCOMPARE(changed.size(), 2);
        QVERIFY(settings->setOptions({VideoPreviewMode::FrameSequence}));
        QCOMPARE(changed.size(), 2);
        // Atomic replacement mirrors a save from another running host.
        QSaveFile replacement(stored.fileName());
        QVERIFY(replacement.open(QIODevice::WriteOnly));
        replacement.write("[video]\npreviewMode=single-frame\n");
        QVERIFY(replacement.commit());
        QTRY_COMPARE(settings->options().videoPreviewMode, VideoPreviewMode::SingleFrame);
        QCOMPARE(changed.size(), 3);
        QSaveFile invalid(stored.fileName());
        QVERIFY(invalid.open(QIODevice::WriteOnly));
        invalid.write("[video]\npreviewMode=not-a-mode\n");
        QVERIFY(invalid.commit());
        QTRY_COMPARE(settings->options().videoPreviewMode, VideoPreviewMode::Playback);
        auto playback = settings->options();
        playback.mediaAutoPlay = true;
        QVERIFY(settings->setOptions(playback));
        stored.sync();
        QCOMPARE(stored.value("video/previewMode").toString(), QStringLiteral("playback"));
        QVERIFY(stored.value("media/autoPlay").toBool());
        settings->reload();
        QVERIFY(settings->options() == playback);
    }
    void imageBackgroundPersistence()
    {
        auto settings = Settings::instance();
        PreviewOptions options;
        options.videoPreviewMode = VideoPreviewMode::SingleFrame;
        options.imageBackgroundEnabled = true;
        options.imageBackgroundColor = QColor(QStringLiteral("#336699"));
        QVERIFY(settings->setOptions(options));
        QSettings stored(QSettings::IniFormat, QSettings::UserScope, "Winix", "Preview");
        QCOMPARE(stored.value("images/backgroundEnabled").toBool(), true);
        QCOMPARE(stored.value("images/backgroundColor").toString(), QStringLiteral("#336699"));
        settings->reload();
        QVERIFY(settings->options() == options);
        // Another host can disable the background while retaining its chosen color.
        QSaveFile replacement(stored.fileName());
        QVERIFY(replacement.open(QIODevice::WriteOnly));
        replacement.write("[images]\nbackgroundColor=#112233\nbackgroundEnabled=false\n\n[video]\npreviewMode=single-frame\n");
        QVERIFY(replacement.commit());
        QTRY_VERIFY(!settings->options().imageBackgroundEnabled);
        QCOMPARE(settings->options().imageBackgroundColor, QColor(QStringLiteral("#112233")));
        // Invalid image preferences fall back without resetting a valid video mode.
        stored.sync();
        stored.setValue("images/backgroundEnabled", "invalid");
        stored.setValue("images/backgroundColor", "#80ffffff");
        stored.sync();
        settings->reload();
        QVERIFY(!settings->options().imageBackgroundEnabled);
        QCOMPARE(settings->options().imageBackgroundColor, QColor(Qt::white));
        QCOMPARE(settings->options().videoPreviewMode, VideoPreviewMode::SingleFrame);
        options.imageBackgroundColor = QColor(10, 20, 30, 128);
        QVERIFY(!settings->setOptions(options));
        options.imageBackgroundColor = QColor();
        QVERIFY(!settings->setOptions(options));
        QVERIFY(!settings->options().imageBackgroundEnabled);
        // Existing configurations with no image fields use the new defaults.
        stored.remove("images");
        stored.sync();
        settings->reload();
        QVERIFY(!settings->options().imageBackgroundEnabled);
        QCOMPARE(settings->options().imageBackgroundColor, QColor(Qt::white));
    }
    void excelBackgroundPersistence()
    {
        auto settings = Settings::instance();
        auto options = settings->options();
        options.excelWhiteBackground = false;
        QVERIFY(settings->setOptions(options));
        QSettings stored(QSettings::IniFormat, QSettings::UserScope, "Winix", "Preview");
        QCOMPARE(stored.value("excel/whiteBackground").toString(), QStringLiteral("false"));
        settings->reload();
        QVERIFY(!settings->options().excelWhiteBackground);

        QSaveFile replacement(stored.fileName());
        QVERIFY(replacement.open(QIODevice::WriteOnly));
        replacement.write("[excel]\nwhiteBackground=true\n");
        QVERIFY(replacement.commit());
        QTRY_VERIFY(settings->options().excelWhiteBackground);
        for (const auto &value : {QStringLiteral("invalid"), QString()}) {
            stored.sync();
            if (value.isEmpty()) {
                stored.remove("excel/whiteBackground");
            } else {
                stored.setValue("excel/whiteBackground", value);
            }
            stored.sync();
            settings->reload();
            QVERIFY(settings->options().excelWhiteBackground);
        }
    }
    void saveFailureDoesNotChangeLiveOptions()
    {
        QFile blocker(m_directory.filePath("not-a-directory"));
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        blocker.close();
        auto settings = Settings::instance();
        const auto before = settings->options();
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, blocker.fileName());
        QVERIFY(!settings->setOptions({VideoPreviewMode::SingleFrame}));
        QCOMPARE(settings->options().videoPreviewMode, before.videoPreviewMode);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_directory.path());
    }
    void previewSizeLimitPersistence()
    {
        auto settings = Settings::instance();
        QCOMPARE(settings->previewSizeLimit(), DefaultPreviewSizeLimit);
        const auto options = settings->options();
        QSignalSpy changed(settings, &Settings::optionsChanged);
        QSettings stored(QSettings::IniFormat, QSettings::UserScope, "Winix", "Preview");

        QVERIFY(settings->setOptions(options, 8192 * MiB));
        QCOMPARE(changed.size(), 1);
        stored.sync();
        QCOMPARE(stored.value("preview/sizeLimitBytes").toLongLong(), 8192 * MiB);
        QVERIFY(settings->setOptions(options));
        settings->reload();
        QCOMPARE(settings->previewSizeLimit(), 8192 * MiB);
        QCOMPARE(changed.size(), 1);

        auto invalidOptions = options;
        invalidOptions.mediaAutoPlay = !options.mediaAutoPlay;
        for (const qint64 invalid : {qint64(0), 96 * MiB, 8192 * MiB + 1}) {
            QVERIFY(!settings->setOptions(invalidOptions, invalid));
        }
        QVERIFY(settings->options() == options);
        QCOMPARE(settings->previewSizeLimit(), 8192 * MiB);
        QCOMPARE(changed.size(), 1);

        QSaveFile replacement(stored.fileName());
        QVERIFY(replacement.open(QIODevice::WriteOnly));
        replacement.write("[preview]\nsizeLimitBytes=67108864\n[video]\npreviewMode=single-frame\n");
        QVERIFY(replacement.commit());
        QTRY_COMPARE(settings->previewSizeLimit(), 64 * MiB);
        QCOMPARE(settings->options().videoPreviewMode, VideoPreviewMode::SingleFrame);
        stored.sync();
        stored.setValue("preview/sizeLimitBytes", "9999999999999999999999");
        stored.sync();
        settings->reload();
        QCOMPARE(settings->previewSizeLimit(), DefaultPreviewSizeLimit);
        QCOMPARE(settings->options().videoPreviewMode, VideoPreviewMode::SingleFrame);
    }
};
QTEST_GUILESS_MAIN(SettingsTest)
#include "settings_test.moc"
