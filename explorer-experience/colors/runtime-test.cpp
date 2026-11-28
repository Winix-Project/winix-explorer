// SPDX-License-Identifier: GPL-2.0-or-later
#include "runtime.h"
#include "experiencecolors.h"
#include "settingspage.h"
#include <KColorScheme>
#include <KConfigGroup>
#include <KSharedConfig>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>
using namespace WinixExplorer;
class ColorTest : public QObject {
 Q_OBJECT
 QTemporaryDir temporary;
 KSharedConfig::Ptr system;
 void writeSystem(const QColor &window,const QColor &view,const QColor &text,const QColor &selection) {
  KConfigGroup(system,"Colors:Window").writeEntry("BackgroundNormal",window);
  KConfigGroup(system,"Colors:Window").writeEntry("ForegroundNormal",text);
  KConfigGroup(system,"Colors:View").writeEntry("BackgroundNormal",view);
  KConfigGroup(system,"Colors:View").writeEntry("ForegroundNormal",text);
  KConfigGroup(system,"Colors:Selection").writeEntry("BackgroundNormal",selection);
  QVERIFY(system->sync());
 }
private Q_SLOTS:
 void initTestCase() {
  QVERIFY(temporary.isValid());
  qputenv("WINIX_COLOR_CONFIG",QFile::encodeName(temporary.filePath("appearance")));
  system=KSharedConfig::openConfig(QDir(qEnvironmentVariable("XDG_CONFIG_HOME")).filePath("kdeglobals"));
  Colors::initialize();
 }
 void defaultDark() {
  QCOMPARE(Colors::mode(),QString("Dark")); QVERIFY(Colors::dark());
  QCOMPARE(qApp->palette().color(QPalette::Window),QColor("#1e1e1e"));
  QCOMPARE(qApp->palette().color(QPalette::Base),QColor("#141414"));
  QCOMPARE(qApp->palette().color(QPalette::Text),QColor("#eaeaea"));
  QCOMPARE(KColorScheme(QPalette::Active,KColorScheme::View).background().color(),QColor("#141414"));
  QCOMPARE(Colors::color("ribbon.text",QPalette::WindowText),QColor("#f3f3f3"));
  QCOMPARE(Colors::color("menu.background"),QColor("#2c2c2c"));
  QCOMPARE(Colors::color("winixcopy.body"),QColor("#2b2b2b"));
  QCOMPARE(Colors::color("storage.used"),QColor("#26a0da"));
  QCOMPARE(Colors::color("checkbox.checked"),QColor("#0099ff"));
 }
 void matchesCapturedPalette() {
  QFile file(QFINDTESTDATA("expected-dark-palette.json"));QVERIFY(file.open(QIODevice::ReadOnly));
  const auto reference=QJsonDocument::fromJson(file.readAll()).object();QCOMPARE(reference.size(),3*int(QPalette::NColorRoles));
  for(int group=0;group<3;++group)for(int role=0;role<QPalette::NColorRoles;++role) {
   const auto expected=QColor(reference.value(QString::number(group)+"/"+QString::number(role)).toString());
   QCOMPARE(qApp->palette().color(QPalette::ColorGroup(group),QPalette::ColorRole(role)).rgba(),expected.rgba());
  }
 }
 void darkIgnoresDesktopChanges() {
  writeSystem(QColor("#fbf7ed"),QColor("#ffffff"),QColor("#102030"),QColor("#ab238e"));
  KConfigGroup(system,"Colors:Header").writeEntry("ForegroundNormal",QColor("#ab238e"));QVERIFY(system->sync());
  qApp->setPalette(KColorScheme::createApplicationPalette(system));
  QTRY_COMPARE(qApp->palette().color(QPalette::Base),QColor("#141414"));
  QCOMPARE(Colors::color("menu.text",QPalette::Text),QColor("#ffffff"));
  QCOMPARE(KColorScheme(QPalette::Active,KColorScheme::Header).foreground().color(),QColor("#dedede"));
 }
 void systemClearsEveryOverride() {
  QVERIFY(Colors::saveMode("System")); QVERIFY(!Colors::dark());
  QVERIFY(qApp->property("KDE_COLOR_SCHEME_PATH").toString().isEmpty());
  QVERIFY(qApp->property("winix.colors.tokens").toMap().isEmpty());
  system->reparseConfiguration(); const auto expected=KColorScheme::createApplicationPalette(system);
  for(int group=0;group<3;++group)for(int role=0;role<QPalette::NColorRoles;++role)
   QCOMPARE(qApp->palette().color(QPalette::ColorGroup(group),QPalette::ColorRole(role)),expected.color(QPalette::ColorGroup(group),QPalette::ColorRole(role)));
  for(const auto *role:{"ribbon.surface","menu.background","winixcopy.body","storage.used","checkbox.checked"})
   QCOMPARE(Colors::color(role,qApp->palette(),QPalette::Highlight),expected.highlight().color());
  QCOMPARE(KColorScheme(QPalette::Active,KColorScheme::View).background().color(),QColor("#ffffff"));
 }
 void followsLiveSystemChange() {
  writeSystem(QColor("#18363a"),QColor("#102b30"),QColor("#fff1d0"),QColor("#c18a32"));
  QTRY_COMPARE(qApp->palette().color(QPalette::Base),QColor("#102b30"));
  QCOMPARE(qApp->palette().color(QPalette::Text),QColor("#fff1d0"));
  QCOMPARE(qApp->palette().color(QPalette::Highlight),QColor("#c18a32"));
 }
 void followsSemanticOnlyChange() {
  class Observer : public QWidget {
  public:
   int changes = 0;
   bool event(QEvent *event) override {
    if(event->type()==QEvent::PaletteChange) ++changes;
    return QWidget::event(event);
   }
  } widget;
  const auto before=qApp->palette();
  const int notifications=widget.changes;
  KConfigGroup(system,"Colors:View").writeEntry("ForegroundNegative",QColor("#d43891"));
  QVERIFY(system->sync());
  QTRY_COMPARE(Colors::semantic("negative",widget.palette()),QColor("#d43891"));
  QTRY_VERIFY(widget.changes>notifications);
  QCOMPARE(qApp->palette(),before);
 }
 void existingAndNewWidgets() {
  QWidget first,second; QLineEdit a(&first),b(&second); first.show();second.show();
  QVERIFY(Colors::saveMode("Dark")); QCoreApplication::processEvents();
  QCOMPARE(a.palette().color(QPalette::Base),QColor("#141414"));
  QCOMPARE(b.palette().color(QPalette::Text),QColor("#eaeaea"));
  QVERIFY(Colors::saveMode("System")); QCoreApplication::processEvents();
  QCOMPARE(a.palette().color(QPalette::Base),QColor("#102b30"));
  QCOMPARE(b.palette().color(QPalette::Text),QColor("#fff1d0"));
  QLineEdit late; QCOMPARE(late.palette().color(QPalette::Base),QColor("#102b30"));
 }
 void settingsDraftDefaultsAndApply() {
  QVERIFY(Colors::saveMode("Dark"));
  { ExplorerExperience::SettingsPage page(nullptr);auto *mode=page.findChild<QComboBox*>("experienceColorMode");QVERIFY(mode);QCOMPARE(mode->currentData().toString(),QString("Dark"));mode->setCurrentIndex(1);QCOMPARE(Colors::mode(),QString("Dark")); }
  ExplorerExperience::SettingsPage page(nullptr);auto *mode=page.findChild<QComboBox*>("experienceColorMode");
  QCOMPARE(mode->currentIndex(),0);mode->setCurrentIndex(1); QVERIFY(page.applySettings());QCOMPARE(Colors::mode(),QString("System"));
  page.restoreDefaults();QCOMPARE(mode->currentIndex(),0);QCOMPARE(Colors::mode(),QString("System")); QVERIFY(page.applySettings());QCOMPARE(Colors::mode(),QString("Dark"));
 }
 void readOnlyFailurePreservesMode() {
  const QString path=Colors::settingsPath();const auto before=QFile::permissions(path);
  QVERIFY(QFile::setPermissions(path,QFileDevice::ReadOwner));
  QVERIFY(!Colors::saveMode("System"));QCOMPARE(Colors::mode(),QString("Dark"));QVERIFY(Colors::dark());
  QVERIFY(QFile::setPermissions(path,before));
 }
 void externalProcessAndPersistence() {
  QProcess child;child.start(QCoreApplication::applicationFilePath(),{"--write-mode","System"});QVERIFY(child.waitForFinished(10000));QCOMPARE(child.exitCode(),0);
  QTRY_VERIFY(!Colors::dark());QCOMPARE(Colors::mode(),QString("System"));
  child.start(QCoreApplication::applicationFilePath(),{"--check-mode","System"});QVERIFY(child.waitForFinished(10000));QCOMPARE(child.exitCode(),0);
  QVERIFY(Colors::saveMode("Dark"));
 }
 void rendersBothDirections() {
  const QString out=qEnvironmentVariable("WINIX_COLOR_SHOTS", temporary.filePath("shots"));QVERIFY(QDir().mkpath(out));
  for(const QString &mode:{QString("Dark"),QString("System")})for(auto direction:{Qt::LeftToRight,Qt::RightToLeft}){
   QVERIFY(Colors::saveMode(mode));ExplorerExperience::SettingsPage page(nullptr);page.setLayoutDirection(direction);page.resize(720,420);page.show();QTest::qWait(80);
   QVERIFY(page.grab().save(out+"/settings-"+mode+(direction==Qt::LeftToRight?"-ltr.png":"-rtl.png")));
  }
 }
 void followsNamedNativeScheme() {
  const QString dir=QDir(qEnvironmentVariable("XDG_DATA_HOME")).filePath("color-schemes");QVERIFY(QDir().mkpath(dir));
  const QString native=dir+"/NativeOnly.colors";QVERIFY(QFile::copy("/usr/share/color-schemes/BreezeDark.colors",native));
  for(const auto &group:system->groupList())if(group.startsWith("Colors:"))KConfigGroup(system,group).deleteGroup();
  KConfigGroup(system,"General").writeEntry("ColorScheme",QStringLiteral("NativeOnly"));QVERIFY(system->sync());
  QVERIFY(Colors::saveMode("System"));QCOMPARE(qApp->property("KDE_COLOR_SCHEME_PATH").toString(),native);
  const auto expected=KColorScheme::createApplicationPalette(KSharedConfig::openConfig(native,KConfig::SimpleConfig));
  QCOMPARE(qApp->palette().color(QPalette::Base).rgba(),expected.color(QPalette::Base).rgba());
  QCOMPARE(KColorScheme(QPalette::Active,KColorScheme::View).background().color().rgba(),expected.color(QPalette::Base).rgba());
  QVERIFY(Colors::saveMode("Dark"));
 }

};
int main(int argc,char **argv){
 // Only subprocess probes inherit the parent's fixture. Ordinary CTest runs
 // must never read or rewrite the desktop's kdeglobals.
 QTemporaryDir profile;
 const bool probe=argc==3 && (QString::fromLocal8Bit(argv[1])=="--write-mode" || QString::fromLocal8Bit(argv[1])=="--check-mode");
 if(!probe) {
  if(!profile.isValid()) return 4;
  for(const auto &kind:{QByteArray("CONFIG"),QByteArray("DATA"),QByteArray("CACHE"),QByteArray("STATE")}) {
   const auto path=profile.filePath(QString::fromLatin1(kind).toLower());
   if(!QDir().mkpath(path)) return 4;
   qputenv("XDG_"+kind+"_HOME",QFile::encodeName(path));
  }
  qunsetenv("WINIXEXPLORER_DESKTOP_CONFIG_HOME");
 }
 QApplication app(argc,argv);app.setApplicationName("color-runtime-test");
 if(argc==3 && QString::fromLocal8Bit(argv[1])=="--write-mode") {Colors::initialize();return Colors::saveMode(QString::fromLocal8Bit(argv[2]))?0:2;}
 if(argc==3 && QString::fromLocal8Bit(argv[1])=="--check-mode") {Colors::initialize();return Colors::mode()==QString::fromLocal8Bit(argv[2])?0:3;}
 ColorTest test;return QTest::qExec(&test,argc,argv);
}
#include "runtime-test.moc"
