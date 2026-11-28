// SPDX-License-Identifier: GPL-2.0-or-later
#include "winixexplorer_generalsettings.h"
#include "winixexplorermainwindow.h"
#include "winixexplorerviewcontainer.h"
#include "plugins/contextmenuhost.h"
#include "plugins/contextmenuplugin.h"
#include "plugins/experiencecolors.h"
#include <KColorScheme>
#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>
#include <QApplication>
#include <QDockWidget>
#include <QFile>
#include <QGraphicsView>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QToolButton>
#include <QSettings>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QToolBar>
using namespace WinixExplorer;
class InterfaceColorsTest : public QObject {
 Q_OBJECT
private Q_SLOTS:
 void actualPanelsAndModes() {
  if(!qEnvironmentVariableIsSet("WINIX_COLOR_CONFIG")) QSKIP("Run with private XDG paths and WINIX_COLOR_CONFIG.");
  KLocalizedString::setApplicationDomain("winixexplorer");
  GeneralSettings::self()->setVersion(202); GeneralSettings::self()->setLockPanels(true);
  ContextMenu::install(*qApp);
  QTemporaryDir fixture;QVERIFY(fixture.isValid());QDir().mkpath(fixture.filePath("A folder"));
  QFile file(fixture.filePath("A sample file.txt"));QVERIFY(file.open(QIODevice::WriteOnly));file.write("Sample text\n");file.close();
  WinixExplorerMainWindow w;
  w.openDirectories({QUrl::fromLocalFile(fixture.path())},false);
  WinixExplorerMainWindow second;
  second.openDirectories({QUrl::fromLocalFile(fixture.path())},false);
  w.resize(1200,760);second.resize(900,600);w.show();second.show();
  if(qEnvironmentVariableIntValue("WINIX_COLOR_EXPECT_NO_PROVIDER")) {
   QVERIFY(!qApp->property("winix.colors.mode").isValid());QVERIFY(!Colors::dark());
   QCOMPARE(Colors::color("menu.background",qApp->palette(),QPalette::Window),qApp->palette().color(QPalette::Window));
   QCOMPARE(Colors::color("ribbon.accent",qApp->palette(),QPalette::Highlight),qApp->palette().color(QPalette::Highlight));
   return;
  }
  QTRY_VERIFY(qApp->property("winix.colors.mode").isValid());
  const QString out=qEnvironmentVariable("WINIX_COLOR_SHOTS");QDir().mkpath(out);
  auto *places=w.findChild<QDockWidget*>("placesDock");auto *info=w.findChild<QDockWidget*>("infoDock");auto *preview=w.findChild<QDockWidget*>("winixPreviewDock");
  QVERIFY(places);QVERIFY(info);QVERIFY(preview);
  for(auto *window:{&w,&second})for(const auto *name:{"terminalDock","foldersDock"})if(auto *dock=window->findChild<QDockWidget*>(name))dock->hide();
  auto *status=preview->findChild<QLabel*>("previewStatus");QVERIFY(status);
  auto *tabs=w.findChild<QToolBar*>("ribbonTabsRow");QVERIFY(tabs);
  QTRY_COMPARE(w.activeViewContainer()->view()->itemsCount(),2);
  auto system=KSharedConfig::openConfig(QDir(qEnvironmentVariable("XDG_CONFIG_HOME")).filePath("kdeglobals"));
  const auto change=[&](const QString &mode,const QColor &window,const QColor &base,const QColor &text,const QColor &highlight) {
   QFile native(QStringLiteral("/usr/share/color-schemes/BreezeLight.colors"));QVERIFY(native.open(QIODevice::ReadOnly));
   QSaveFile nativeConfig(system->name());QVERIFY(nativeConfig.open(QIODevice::WriteOnly));nativeConfig.write(native.readAll());QVERIFY(nativeConfig.commit());system->reparseConfiguration();
   for(const auto &group:{QString("Colors:Window"),QString("Colors:Button"),QString("Colors:View")}) {
    KConfigGroup colors(system,group);colors.writeEntry("BackgroundNormal",group=="Colors:View"?base:window);colors.writeEntry("ForegroundNormal",text);colors.writeEntry("ForegroundInactive",window.lightness()<128?QColor("#bac9b3"):QColor("#707d8a"));
   }
   KConfigGroup(system,"Colors:Selection").writeEntry("BackgroundNormal",highlight);
   KConfigGroup(system,"Colors:Selection").writeEntry("ForegroundNormal",QColor("#ffffff"));QVERIFY(system->sync());
   QSettings settings(qEnvironmentVariable("WINIX_COLOR_CONFIG"),QSettings::IniFormat);settings.setValue("Appearance/Mode",mode);settings.sync();
  };
  const QStringList scenarios{"Dark-captured","System-light","Dark-on-light","System-custom","Dark-on-custom"};
  for(const auto &scenario:scenarios){
   const bool dark=scenario.startsWith("Dark");const bool custom=scenario.contains("custom");
   const QColor window=custom?QColor("#243b32"):QColor("#eff0f1");
   const QColor base=custom?QColor("#16271f"):QColor("#ffffff");
   const QColor text=custom?QColor("#f3e8c8"):QColor("#232629");
   const QColor highlight=custom?QColor("#8e257d"):QColor("#3daee9");
   change(dark?"Dark":"System",window,base,text,highlight);
   QTRY_COMPARE(Colors::dark(),dark);
   QTRY_COMPARE(qApp->palette().color(QPalette::Base),dark?QColor("#141414"):base);
   QTRY_COMPARE(second.palette().color(QPalette::Window),dark?QColor("#1e1e1e"):window);
   QTRY_COMPARE(places->palette().color(QPalette::Window),dark?QColor("#141414"):window);
   QCOMPARE(KColorScheme(QPalette::Active,KColorScheme::View).background().color(),dark?QColor("#141414"):base);
   QCOMPARE(status->palette().color(QPalette::Window),dark?QColor("#1e1e1e"):window);
   QCOMPARE(info->palette().color(QPalette::Window),dark?QColor("#1e1e1e"):window);
   const auto border=Colors::css(Colors::color("ribbon.surface",qApp->palette(),QPalette::Window));
   QTRY_VERIFY(w.findChild<QToolBar*>("ribbonCommandRow")->styleSheet().contains(border));
   qInfo()<<"SCENARIO"<<scenario<<qApp->property("KDE_COLOR_SCHEME_PATH");
   const QColor headerText=KColorScheme(QPalette::Active,KColorScheme::Header).foreground().color();
   QTRY_COMPARE(w.menuBar()->palette().color(QPalette::Active,QPalette::WindowText),headerText);
   for(auto *heading:w.findChildren<QToolButton*>())if(heading->text()==QStringLiteral("File info"))QCOMPARE(heading->palette().color(QPalette::ButtonText),qApp->palette().color(QPalette::ButtonText));
   w.setLayoutDirection(scenario=="System-custom"?Qt::RightToLeft:Qt::LeftToRight);
   info->hide();preview->show();QTest::qWait(100);QVERIFY(w.grab().save(out+"/"+scenario+"-preview.png"));
   preview->hide();info->show();w.activeViewContainer()->view()->selectAll();QTest::qWait(120);QVERIFY(w.grab().save(out+"/"+scenario+"-details-selected.png"));
   QMenu menu(&w);ContextMenu::mark(menu,"A1");menu.addAction("A normal command");auto *disabled=menu.addAction("Disabled command");disabled->setEnabled(false);menu.addSeparator();menu.addAction("Another command");
   QTimer::singleShot(120,&menu,[&]{for(auto *v:QApplication::topLevelWidgets())if(auto *popup=qobject_cast<QMenu*>(v);popup&&popup->isVisible()){
    popup->setActiveAction(popup->actions().first());popup->grab().save(out+"/"+scenario+"-menu.png");popup->close();}});
   ContextMenu::exec(menu,w.mapToGlobal(QPoint(300,250)));
   // This PC uses the same native palette and centralized storage-bar colors.
   second.openDirectories({QUrl("thispc:/")},false);QTest::qWait(100);
   auto *page=second.findChild<QWidget*>("thisPcView");QVERIFY(page);
   QCOMPARE(page->palette().color(QPalette::Base),dark?QColor("#141414"):base);
   QVERIFY(second.grab().save(out+"/"+scenario+"-thispc.png"));
  }
 }
};
QTEST_MAIN(InterfaceColorsTest)
#include "interfacecolorstest.moc"
