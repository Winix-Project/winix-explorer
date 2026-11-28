// SPDX-License-Identifier: GPL-2.0-or-later
#include "scrollbarstyle.h"
#include "runtime.h"
#include "experiencecolors.h"

#include <QFile>
#include <QImage>
#include <QPainter>
#include <QProxyStyle>
#include <QScrollBar>
#include <QStyleFactory>
#include <QStyleOptionSlider>
#include <QTemporaryDir>
#include <QTest>

class ScrollBarStyleTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_profile;
    QStyle *m_style = nullptr;

    QImage render(QScrollBar &bar, QStyleOptionSlider option, qreal scale, QStyle *style = nullptr)
    {
        QImage image(QSize(qRound(option.rect.width() * scale), qRound(option.rect.height() * scale)), QImage::Format_ARGB32_Premultiplied);
        image.setDevicePixelRatio(scale);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        (style ? style : m_style)->drawControl(QStyle::CE_ScrollBarSlider, &option, &painter, &bar);
        return image;
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_profile.isValid());
        qputenv("WINIX_COLOR_CONFIG", QFile::encodeName(m_profile.filePath("appearance")));
        WinixExplorer::Colors::initialize();
        m_style = ExplorerExperience::createScrollBarStyle(QStyleFactory::create("breeze"), [](const QWidget *widget) {
            return widget->property("target").toBool();
        });
        QVERIFY(m_style);
        qApp->setStyle(m_style);
    }

    void darkFeedback_data()
    {
        QTest::addColumn<bool>("horizontal");
        QTest::addColumn<bool>("rtl");
        QTest::addColumn<qreal>("scale");
        for (bool horizontal : {false, true}) for (bool rtl : {false, true}) for (qreal scale : {1.0, 1.25, 1.5, 2.0})
            QTest::newRow(qPrintable(QString("%1-%2-%3").arg(horizontal ? "horizontal" : "vertical").arg(rtl ? "RTL" : "LTR").arg(scale)))
                << horizontal << rtl << scale;
    }

    void darkFeedback()
    {
        QFETCH(bool, horizontal);
        QFETCH(bool, rtl);
        QFETCH(qreal, scale);
        QVERIFY(WinixExplorer::Colors::saveMode("Dark"));
        QScrollBar bar(horizontal ? Qt::Horizontal : Qt::Vertical);
        bar.setProperty("target", true);
        QStyleOptionSlider option;
        option.initFrom(&bar);
        option.rect = horizontal ? QRect(0, 0, 140, 20) : QRect(0, 0, 20, 140);
        option.direction = rtl ? Qt::RightToLeft : Qt::LeftToRight;
        option.orientation = bar.orientation();
        option.state = QStyle::State_Enabled | QStyle::State_Active;
        if (horizontal) option.state |= QStyle::State_Horizontal;
        const auto resting = render(bar, option, scale);
        option.state |= QStyle::State_HasFocus;
        QCOMPARE(render(bar, option, scale), resting);
        option.state |= QStyle::State_MouseOver;
        option.activeSubControls = QStyle::SC_ScrollBarSlider;
        const auto hovered = render(bar, option, scale);
        option.state &= ~QStyle::State_MouseOver;
        bar.setSliderDown(true);
        QCOMPARE(render(bar, option, scale), hovered);
        bar.setSliderDown(false);
        QCOMPARE(render(bar, option, scale), resting);
        option.state &= ~QStyle::State_Enabled;
        const auto disabled = render(bar, option, scale);

        const auto checkProfile = [&](const QImage &image, int expectedWidth, const char *role) {
            int count = 0;
            QColor center;
            const int length = horizontal ? image.height() : image.width();
            for (int i = 0; i < length; ++i) {
                const QColor pixel = horizontal ? image.pixelColor(image.width() / 2, i) : image.pixelColor(i, image.height() / 2);
                if (pixel.alpha()) { ++count; center = pixel; }
            }
            QCOMPARE(count, expectedWidth);
            QCOMPARE(center, WinixExplorer::Colors::color(role));
            QCOMPARE(center.red(), center.green());
            QCOMPARE(center.green(), center.blue());
        };
        checkProfile(resting, qRound(5.6 * scale), "scrollbar.thumb");
        checkProfile(hovered, qRound(7.6 * scale), "scrollbar.hover");
        checkProfile(disabled, qRound(5.6 * scale), "scrollbar.disabled");
        QVERIFY(WinixExplorer::Colors::color("scrollbar.hover").lightness() > WinixExplorer::Colors::color("scrollbar.thumb").lightness());

        // Appearance cannot change the native drag area, page regions or arrows.
        auto *base = qobject_cast<QProxyStyle *>(m_style)->baseStyle();
        for (auto control : {QStyle::SC_ScrollBarSlider, QStyle::SC_ScrollBarGroove, QStyle::SC_ScrollBarAddPage, QStyle::SC_ScrollBarSubPage})
            QCOMPARE(m_style->subControlRect(QStyle::CC_ScrollBar, &option, control, &bar), base->subControlRect(QStyle::CC_ScrollBar, &option, control, &bar));
    }

    void nonTargetAndSystem()
    {
        auto *base = qobject_cast<QProxyStyle *>(m_style)->baseStyle();
        QScrollBar bar(Qt::Horizontal);
        QStyleOptionSlider option;
        option.initFrom(&bar);
        option.rect = QRect(0, 0, 140, 20);
        option.orientation = Qt::Horizontal;
        option.state = QStyle::State_Enabled | QStyle::State_Horizontal | QStyle::State_MouseOver;
        option.activeSubControls = QStyle::SC_ScrollBarSlider;
        for (const QString mode : {QStringLiteral("Dark"), QStringLiteral("System"), QStringLiteral("Dark")}) {
            QVERIFY(WinixExplorer::Colors::saveMode(mode));
            option.palette = qApp->palette();
            bar.setProperty("target", false);
            QCOMPARE(render(bar, option, 1.25), render(bar, option, 1.25, base));
            if (mode == QLatin1String("System")) {
                bar.setProperty("target", true);
                QCOMPARE(render(bar, option, 1.25), render(bar, option, 1.25, base));
            }
        }
    }
};

QTEST_MAIN(ScrollBarStyleTest)
#include "scrollbarstyletest.moc"
