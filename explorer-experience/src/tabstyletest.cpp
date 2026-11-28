// SPDX-License-Identifier: GPL-2.0-or-later
#include "scrollbarstyle.h"
#include "settingspage.h"
#include "tabpreferences.h"
#include "runtime.h"
#include "experiencecolors.h"

#include <KContextualHelpButton>
#include <QCheckBox>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QImage>
#include <QMainWindow>
#include <QPainter>
#include <QProcess>
#include <QProxyStyle>
#include <QStyleFactory>
#include <QStyleOption>
#include <QTabBar>
#include <QTabWidget>
#include <QTest>
#include <QTemporaryDir>

// Exercise the same class filter without introducing a host link dependency.
class WinixExplorerTabBar : public QTabBar
{
    Q_OBJECT
public:
    WinixExplorerTabBar() { setMovable(true); setTabsClosable(true); setExpanding(false); }
};

class TabStyleTest : public QObject
{
    Q_OBJECT
    QStyle *m_style = nullptr;
    KConfigGroup group() { return KConfigGroup(ExplorerExperience::tabPreferences(), QStringLiteral("ExplorerExperience")); }
    QCheckBox *option(ExplorerExperience::SettingsPage &page) { return page.findChild<QCheckBox *>("underlineActiveFolderTab"); }
    QImage render(QStyle::ControlElement element, const QStyleOption &opt, QWidget &widget, qreal scale, QStyle *style = nullptr)
    {
        QImage image(QSize(qRound(opt.rect.width() * scale), qRound(opt.rect.height() * scale)), QImage::Format_ARGB32_Premultiplied);
        image.setDevicePixelRatio(scale); image.fill(Qt::transparent);
        QPainter painter(&image);
        (style ? style : m_style)->drawControl(element, &opt, &painter, &widget);
        return image;
    }
    QImage base(QWidget &bar, qreal scale)
    {
        QStyleOptionTabBarBase opt; opt.initFrom(&bar); opt.rect = QRect(0,0,200,4); opt.shape = QTabBar::RoundedNorth;
        QImage image(QSize(qRound(200*scale),qRound(4*scale)),QImage::Format_ARGB32_Premultiplied);
        image.setDevicePixelRatio(scale); image.fill(Qt::transparent); QPainter p(&image);
        m_style->drawPrimitive(QStyle::PE_FrameTabBarBase,&opt,&p,&bar); return image;
    }
    void save(bool enabled)
    {
        ExplorerExperience::SettingsPage page(nullptr); option(page)->setChecked(enabled); QVERIFY(page.applySettings());
        // KConfig notifications are asynchronous, including same-process saves.
        QTest::qWait(80);
    }
private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(qEnvironmentVariableIsSet("WINIX_TAB_TEST_PROFILE"));
        group().deleteEntry("UnderlineActiveFolderTab"); QVERIFY(group().sync());
        WinixExplorer::Colors::initialize();
        m_style = ExplorerExperience::createScrollBarStyle(QStyleFactory::create("breeze"), [](const QWidget *) { return false; });
        QVERIFY(m_style); qApp->setStyle(m_style);
    }
    void settingsLifecycle()
    {
        QVERIFY(ExplorerExperience::underlineActiveFolderTab());
        { ExplorerExperience::SettingsPage page(nullptr); QVERIFY(option(page)); QVERIFY(option(page)->isChecked());
          QVERIFY(page.findChild<KContextualHelpButton *>("underlineActiveFolderTabHelp"));
          option(page)->setChecked(false); }
        QVERIFY(ExplorerExperience::underlineActiveFolderTab()); // Cancel discards drafts.
        save(false); QVERIFY(!ExplorerExperience::underlineActiveFolderTab());
        QProcess process; process.start(QCoreApplication::applicationFilePath(), {"--read-disabled"});
        QVERIFY(process.waitForFinished()); QCOMPARE(process.exitCode(),0);
        { ExplorerExperience::SettingsPage page(nullptr); QVERIFY(!option(page)->isChecked());
          page.restoreDefaults(); QVERIFY(option(page)->isChecked()); QVERIFY(!ExplorerExperience::underlineActiveFolderTab()); }
        QVERIFY(!ExplorerExperience::underlineActiveFolderTab()); // Defaults are staged.
        { ExplorerExperience::SettingsPage page(nullptr); page.restoreDefaults(); QVERIFY(page.applySettings()); }
        QTest::qWait(80); QVERIFY(ExplorerExperience::underlineActiveFolderTab());
    }
    void appearance_data()
    {
        QTest::addColumn<QString>("mode"); QTest::addColumn<bool>("rtl"); QTest::addColumn<qreal>("scale");
        for (const auto &mode : {QStringLiteral("Dark"),QStringLiteral("System")})
            for (bool rtl : {false,true}) for (qreal scale : {1.0,1.25,1.5,2.0})
                QTest::newRow(qPrintable(QString("%1-%2-%3").arg(mode).arg(rtl).arg(scale))) << mode << rtl << scale;
    }
    void appearance()
    {
        QFETCH(QString,mode); QFETCH(bool,rtl); QFETCH(qreal,scale);
        QVERIFY(WinixExplorer::Colors::saveMode(mode)); save(true);
        WinixExplorerTabBar bar; bar.setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        QStyleOptionTab tab; tab.initFrom(&bar); tab.rect=QRect(0,0,120,32); tab.shape=QTabBar::RoundedNorth;
        tab.state=QStyle::State_Enabled|QStyle::State_Active|QStyle::State_Selected;
        auto selected=render(QStyle::CE_TabBarTabShape,tab,bar,scale);
        const int x=selected.width()/2, y=selected.height()/2;
        auto *native=qobject_cast<QProxyStyle *>(m_style)->baseStyle();
        const auto originalFrame=render(QStyle::CE_TabBarTabShape,tab,bar,scale,native);
        // Preserve native side strokes and rounded corners while making the top
        // a single outline of the same thickness/color, without the old band.
        QCOMPARE(selected.pixelColor(0,y),originalFrame.pixelColor(0,y));
        QCOMPARE(selected.pixelColor(selected.width()-1,y),originalFrame.pixelColor(selected.width()-1,y));
        QCOMPARE(selected.pixelColor(x,0),selected.pixelColor(0,y));
        QVERIFY(selected.pixelColor(x,0)!=tab.palette.color(QPalette::Window));
        QCOMPARE(selected.pixelColor(x,qCeil(1.001*scale)),tab.palette.color(QPalette::Window));
        QCOMPARE(selected.pixelColor(0,0).alpha(),0);
        QCOMPARE(selected.pixelColor(selected.width()-1,0).alpha(),0);
        const auto line=base(bar,scale);
        QCOMPARE(line.pixelColor(x,line.height()-2),tab.palette.color(QPalette::Window));
        const auto accent=WinixExplorer::Colors::color("ribbon.accent",tab.palette,QPalette::Highlight);
        QCOMPARE(selected.pixelColor(x,selected.height()-1),accent);
        const QColor background=tab.palette.color(QPalette::Window);
        auto channel=[](const QColor &color,int i) { return i==0 ? color.red() : i==1 ? color.green() : color.blue(); };
        int component=0;
        for(int i=1;i<3;++i) if(qAbs(channel(accent,i)-channel(background,i))>qAbs(channel(accent,component)-channel(background,component)))component=i;
        qreal coverage=0;
        for(int row=selected.height()-8;row<selected.height();++row)
            coverage+=qreal(channel(selected.pixelColor(x,row),component)-channel(background,component))/(channel(accent,component)-channel(background,component));
        QVERIFY2(qAbs(coverage-1.5*scale)<0.04,"Underline must remain thinner than the Ribbon's two logical pixels");
        tab.state &= ~QStyle::State_Selected;
        auto inactive=render(QStyle::CE_TabBarTabShape,tab,bar,scale);
        QVERIFY(inactive!=selected);
        QCOMPARE(inactive,render(QStyle::CE_TabBarTabShape,tab,bar,scale,native));
        tab.state |= QStyle::State_MouseOver;
        render(QStyle::CE_TabBarTabShape,tab,bar,scale); QTest::qWait(200);
        QVERIFY(render(QStyle::CE_TabBarTabShape,tab,bar,scale)!=inactive);
        tab.state &= ~QStyle::State_MouseOver; tab.state |= QStyle::State_Selected;
        QTabBar other; other.setObjectName("ribbonTabs");
        QCOMPARE(render(QStyle::CE_TabBarTabShape,tab,other,scale),render(QStyle::CE_TabBarTabShape,tab,other,scale,native));
        save(false);
        QCOMPARE(base(bar,scale),line); // The fixed divider is independent.
        QCOMPARE(render(QStyle::CE_TabBarTabShape,tab,bar,scale),render(QStyle::CE_TabBarTabShape,tab,bar,scale,native));
        save(true);
        QCOMPARE(render(QStyle::CE_TabBarTabShape,tab,bar,scale),selected); // Live update on an existing bar.
    }
    void renderedStrip_data() { appearance_data(); }
    void renderedStrip()
    {
        QFETCH(QString,mode); QFETCH(bool,rtl); QFETCH(qreal,scale);
        QVERIFY(WinixExplorer::Colors::saveMode(mode));
        class Tabs : public QTabWidget { public: Tabs() { setTabBar(new WinixExplorerTabBar); } } tabs;
        tabs.setDocumentMode(true); tabs.setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        tabs.addTab(new QWidget,"Downloads"); tabs.addTab(new QWidget,"tests"); tabs.addTab(new QWidget,"logsRealTimeTest");
        tabs.resize(639,200); tabs.show(); tabs.setCurrentIndex(1); QTest::qWait(30);
        auto *bar=tabs.findChild<WinixExplorerTabBar *>(); QVERIFY(bar);
        QColor expected;
        for(bool enabled:{true,false}) {
            save(enabled);
            QImage image(QSize(qRound(bar->width()*scale),qRound(bar->height()*scale)),QImage::Format_ARGB32_Premultiplied);
            image.setDevicePixelRatio(scale); image.fill(Qt::transparent);
            { QPainter painter(&image); bar->render(&painter); }
            const QColor divider=image.pixelColor(0,image.height()-1);
            if(enabled) expected=divider; else QCOMPARE(divider,expected);
            for(int x=0;x<image.width();++x) QCOMPARE(image.pixelColor(x,image.height()-1),divider);
            const int inactiveCenter=qRound(bar->tabRect(0).center().x()*scale);
            QVERIFY(image.pixelColor(inactiveCenter,image.height()-2)!=divider);
        }
    }
    void matchesPaneDivider()
    {
        for (const auto &mode : {QStringLiteral("Dark"),QStringLiteral("System")}) {
            QVERIFY(WinixExplorer::Colors::saveMode(mode));
            QMainWindow window; window.resize(400,200); auto *dock=new QDockWidget(&window); dock->setObjectName("placesDock");
            window.addDockWidget(Qt::LeftDockWidgetArea,dock); window.show(); QTest::qWait(50);
            QStyleOption opt; opt.initFrom(&window); opt.rect=QRect(dock->geometry().right()+1,dock->geometry().top(),1,80);
            QImage image(1,80,QImage::Format_ARGB32_Premultiplied); image.fill(Qt::transparent); QPainter p(&image);
            p.translate(-opt.rect.topLeft()); m_style->drawPrimitive(QStyle::PE_IndicatorDockWidgetResizeHandle,&opt,&p,&window); p.end();
            WinixExplorerTabBar bar; auto divider=base(bar,1);
            QCOMPARE(divider.pixelColor(40,divider.height()-1),image.pixelColor(0,40));
        }
    }
};

int main(int argc,char **argv)
{
    QTemporaryDir profile;
    const bool reader = argc == 2 && QByteArray(argv[1]) == "--read-disabled";
    if (!reader) {
        const QString previous = qEnvironmentVariable("XDG_CONFIG_HOME");
        for (const auto *name : {"config", "data", "cache", "state"}) {
            const auto path = profile.filePath(QString::fromLatin1(name));
            QDir().mkpath(path);
            qputenv((QByteArray("XDG_") + QByteArray(name).toUpper() + "_HOME").constData(), QFile::encodeName(path));
        }
        if (!previous.isEmpty()) QFile::copy(previous + "/kdeglobals", profile.filePath("config/kdeglobals"));
        qputenv("WINIX_COLOR_CONFIG", QFile::encodeName(profile.filePath("config/appearance")));
        qputenv("WINIX_TAB_TEST_PROFILE", "1");
    }
    QApplication app(argc,argv);
    if (app.arguments().contains("--read-disabled")) return ExplorerExperience::underlineActiveFolderTab() ? 1 : 0;
    TabStyleTest test; return QTest::qExec(&test,argc,argv);
}
#include "tabstyletest.moc"
