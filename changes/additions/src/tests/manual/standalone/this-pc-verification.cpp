#include <KActionCollection>
#include <KIO/FileSystemFreeSpaceJob>
#include <KXmlGuiWindow>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDebug>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QLabel>
#include <QListView>
#include <QMimeData>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <QTreeView>
#include <QUrl>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <dlfcn.h>

namespace {
constexpr KIO::filesize_t testMiB = 1024 * 1024;
bool usesTestCapacity(const QUrl &url)
{
    return qEnvironmentVariableIsSet("THIS_PC_TEST_FREE") && url.toLocalFile() == qEnvironmentVariable("THIS_PC_FIXTURE") + "/USB";
}
}

KIO::filesize_t KIO::FileSystemFreeSpaceJob::size() const
{
    if (usesTestCapacity(url())) {
        return 10000 * testMiB;
    }
    static auto original = reinterpret_cast<filesize_t (*)(const FileSystemFreeSpaceJob *)>(
        dlsym(RTLD_NEXT, "_ZNK3KIO22FileSystemFreeSpaceJob4sizeEv"));
    return original(this);
}

KIO::filesize_t KIO::FileSystemFreeSpaceJob::availableSize() const
{
    if (usesTestCapacity(url())) {
        return qEnvironmentVariableIntValue("THIS_PC_TEST_FREE") * testMiB;
    }
    static auto original = reinterpret_cast<filesize_t (*)(const FileSystemFreeSpaceJob *)>(
        dlsym(RTLD_NEXT, "_ZNK3KIO22FileSystemFreeSpaceJob13availableSizeEv"));
    return original(this);
}

namespace {
int bandHeight(QAbstractItemView *view, const QModelIndex &index, QColor color)
{
    if (!index.isValid()) {
        return 0;
    }
    const QImage image = view->viewport()->grab().toImage();
    const QRect rect = view->visualRect(index).intersected(image.rect());
    int height = 0;
    for (int y = rect.top(); y <= rect.bottom(); ++y) {
        int matched = 0;
        for (int x = rect.left(); x <= rect.right(); ++x) {
            matched += image.pixelColor(x, y) == color;
        }
        height += matched >= 15;
    }
    return height;
}

bool hasRoundedFill(QAbstractItemView *view, const QModelIndex &index, QColor color)
{
    const QImage image = view->viewport()->grab().toImage();
    const QRect itemRect = view->visualRect(index).intersected(image.rect());
    QRect fill;
    for (int y = itemRect.top(); y <= itemRect.bottom(); ++y) {
        for (int x = itemRect.left(); x <= itemRect.right(); ++x) {
            if (image.pixelColor(x, y) == color) {
                fill |= QRect(x, y, 1, 1);
            }
        }
    }
    return fill.width() >= 15 && fill.height() == 14
        && image.pixelColor(fill.topLeft()) != color
        && image.pixelColor(fill.topRight()) != color
        && image.pixelColor(fill.bottomLeft()) != color
        && image.pixelColor(fill.bottomRight()) != color;
}

template <typename Predicate>
bool waitFor(Predicate condition, int timeout = 5000)
{
    QElapsedTimer timer;
    timer.start();
    while (!condition() && timer.elapsed() < timeout) {
        QTest::qWait(35);
    }
    return condition();
}

#define CHECK(condition) do { if (!(condition)) { qCritical() << "Failed at line" << __LINE__ << #condition; return false; } } while (false)

QAction *action(QWidget *window, const char *name)
{
    return qobject_cast<KXmlGuiWindow *>(window)->actionCollection()->action(QString::fromLatin1(name));
}

QWidget *visiblePage(QWidget *window)
{
    for (auto *page : window->findChildren<QWidget *>(QStringLiteral("thisPcView"))) {
        if (page->isVisible()) {
            return page;
        }
    }
    return nullptr;
}

bool verify(QWidget *window, QDockWidget *dock)
{
    auto *places = qobject_cast<QListView *>(dock->widget());
    CHECK(places && places->model()->rowCount() > 1);
    const auto first = places->model()->index(0, 0);
    for (int row = 0; row < places->model()->rowCount(); ++row) {
        qInfo() << "Places row" << row << places->model()->index(row, 0).data();
    }
    CHECK(first.data().toString() == QStringLiteral("This PC"));
    CHECK(places->model()->index(1, 0).data().toString() == QStringLiteral("Home"));
    qInfo() << "Places:" << first.data() << places->model()->index(1, 0).data();

    window->resize(1000, 640);
    window->activateWindow();
    if (qEnvironmentVariableIsSet("THIS_PC_STARTUP")) {
        CHECK(visiblePage(window));
        if (qEnvironmentVariableIsSet("THIS_PC_PERSISTENCE")) {
            CHECK(action(window, "compact")->isChecked());
            CHECK(visiblePage(window)->findChild<QListView *>("thisPcFolders")->iconSize().width() > 22);
        }
        if (qEnvironmentVariableIsSet("THIS_PC_CAPACITY_IMAGE")) {
            auto *drives = visiblePage(window)->findChild<QListView *>("thisPcDrives");
            const auto blue = QColor(0x26a0da);
            const auto red = QColor(0xda2626);
            CHECK(waitFor([&] {
                bool hasBlue = false;
                bool hasRed = false;
                bool hasGrayTrack = false;
                for (int row = 0; row < drives->model()->rowCount(drives->rootIndex()); ++row) {
                    const auto index = drives->model()->index(row, 0, drives->rootIndex());
                    hasBlue |= bandHeight(drives, index, blue) == 14;
                    hasRed |= bandHeight(drives, index, red) == 14;
                    hasGrayTrack |= bandHeight(drives, index, QColor(0xa8a8a8)) > 0;
                }
                return hasBlue && hasRed && hasGrayTrack;
            }));
            QTest::qWait(120);
            CHECK(window->grab().save(qEnvironmentVariable("THIS_PC_CAPACITY_IMAGE")));
        }
        qInfo() << "Direct address and saved Compact zoom work after process restart.";
        return true;
    }

    QTest::qWait(125);
    const QRect firstRow = places->visualRect(first);
    const QPoint firstRowCenter(firstRow.center().x(), firstRow.bottom() - 8);
    QTest::mousePress(places->viewport(), Qt::LeftButton, Qt::NoModifier, firstRowCenter);
    QTest::qWait(125);
    QTest::mouseRelease(places->viewport(), Qt::LeftButton, Qt::NoModifier, firstRowCenter);
    qInfo() << "Activated sidebar row" << firstRow << places->indexAt(firstRowCenter).data() << window->windowTitle();
    CHECK(waitFor([&] { return visiblePage(window) != nullptr; }));
    auto *page = visiblePage(window);
    CHECK(window->windowTitle().contains(QStringLiteral("This PC")));
    auto *viewContainer = page->parentWidget()->parentWidget();
    QLabel *statusLabel = nullptr;
    for (auto *widget : viewContainer->findChildren<QWidget *>(Qt::FindDirectChildrenOnly)) {
        if (QByteArrayView(widget->metaObject()->className()) == "WinixExplorerStatusBar") {
            statusLabel = widget->findChild<QLabel *>();
            break;
        }
    }
    CHECK(statusLabel);
    CHECK(waitFor([&] { return statusLabel->text().isEmpty(); }));
    qInfo() << "This PC keeps its window title and has empty status text.";
    auto *folders = page->findChild<QListView *>("thisPcFolders");
    auto *drives = page->findChild<QListView *>("thisPcDrives");
    auto *details = page->findChild<QTreeView *>("thisPcDetails");
    CHECK(folders && drives && details && folders->isVisible() && drives->isVisible() && !details->isVisible());
    auto *body = folders->parentWidget();
    QWidget reference(body->parentWidget());
    const auto defaultMargins = (new QVBoxLayout(&reference))->contentsMargins();
    const auto margins = body->layout()->contentsMargins();
    CHECK(margins == defaultMargins + QMargins(8, 8, 8, 0));
    const auto marginsFit = [&] {
        auto *heading = qobject_cast<QLabel *>(body->layout()->itemAt(0)->widget());
        return heading && heading->geometry().top() == margins.top()
            && folders->geometry().left() == margins.left()
            && body->width() - folders->geometry().right() - 1 == margins.right()
            && drives->geometry().left() == margins.left()
            && body->width() - drives->geometry().right() - 1 == margins.right()
            && folders->gridSize().width() <= folders->viewport()->width()
            && drives->gridSize().width() <= drives->viewport()->width();
    };
    CHECK(waitFor(marginsFit));
    qInfo() << "Icons margins compared to Qt defaults:" << margins - defaultMargins;
    CHECK(folders->model()->rowCount(folders->rootIndex()) == 6);
    CHECK(drives->model()->rowCount(drives->rootIndex()) > 0);
    QModelIndex system;
    for (int i = 0; i < drives->model()->rowCount(drives->rootIndex()); ++i) {
        const auto index = drives->model()->index(i, 0, drives->rootIndex());
        if (index.data().toString().startsWith(QStringLiteral("System ("))) {
            system = index;
            break;
        }
    }
    CHECK(system.isValid());
    qInfo() << "Folders and drives:" << folders->model()->rowCount(folders->rootIndex()) << drives->model()->rowCount(drives->rootIndex());
    CHECK(waitFor([&] { return !system.siblingAtColumn(2).data().toString().isEmpty(); }, 10000));
    qInfo() << "Disk capacity reported:" << system.data() << system.siblingAtColumn(1).data() << system.siblingAtColumn(2).data();
    if (qEnvironmentVariableIsSet("THIS_PC_IMAGE")) {
        CHECK(window->grab().save(qEnvironmentVariable("THIS_PC_IMAGE")));
    }

    auto *clipboard = QApplication::clipboard();
    auto *mime = new QMimeData;
    const auto fixture = qEnvironmentVariable("THIS_PC_FIXTURE");
    mime->setUrls({QUrl::fromLocalFile(fixture + "/sentinel.txt")});
    clipboard->setMimeData(mime);
    for (const auto *name : {"edit_cut", "edit_copy", "edit_paste", "movetotrash", "deletefile", "create_dir", "create_file", "edit_undo"}) {
        auto *item = action(window, name);
        qInfo() << name << item << (item && item->isEnabled());
        CHECK(item && !item->isEnabled());
    }
    folders->setFocus();
    for (const auto &key : {Qt::Key_C, Qt::Key_X, Qt::Key_V}) {
        QTest::keyClick(folders, key, Qt::ControlModifier);
    }
    QTest::keyClick(folders, Qt::Key_Delete);
    CHECK(clipboard->mimeData()->urls() == QList<QUrl>{QUrl::fromLocalFile(fixture + "/sentinel.txt")});
    CHECK(QFile::exists(fixture + "/sentinel.txt"));

    const auto firstFolderName = folders->model()->index(0, 0, folders->rootIndex()).data().toString();
    action(window, "descending")->trigger();
    CHECK(folders->model()->index(0, 0, folders->rootIndex()).data().toString() != firstFolderName);
    action(window, "ascending")->trigger();
    CHECK(folders->model()->index(0, 0, folders->rootIndex()).data().toString() == firstFolderName);

    const int originalIconSize = folders->iconSize().width();
    QWheelEvent wheel(QPointF(8, 8), QPointF(8, 8), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(folders->viewport(), &wheel);
    CHECK(folders->iconSize().width() > originalIconSize);
    QTest::keyClick(folders, Qt::Key_3, Qt::ControlModifier);
    CHECK(waitFor([&] { return details->isVisible(); }));
    CHECK(action(window, "details")->isChecked());
    CHECK(details->model()->headerData(2, Qt::Horizontal).toString() == QStringLiteral("Free Space"));
    QTest::keyClick(details, Qt::Key_2, Qt::ControlModifier);
    CHECK(waitFor([&] { return folders->isVisible() && action(window, "compact")->isChecked(); }));
    CHECK(waitFor(marginsFit));
    qInfo() << "Compact columns respect both horizontal margins.";
    const int compactIconSize = folders->iconSize().width();
    QWheelEvent compactWheel(QPointF(8, 8), QPointF(8, 8), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(folders->viewport(), &compactWheel);
    CHECK(folders->iconSize().width() > compactIconSize);

    QModelIndex downloads;
    for (int i = 0; i < folders->model()->rowCount(folders->rootIndex()); ++i) {
        const auto index = folders->model()->index(i, 0, folders->rootIndex());
        if (index.data(Qt::ToolTipRole).toString().contains(fixture + "/Incoming")) {
            downloads = index;
            break;
        }
    }
    CHECK(downloads.isValid());
    folders->setCurrentIndex(downloads);
    QTest::keyClick(folders, Qt::Key_Return);
    CHECK(waitFor([&] { return !visiblePage(window) && action(window, "edit_paste")->isEnabled(); }));
    CHECK(action(window, "edit_copy")->isEnabled() && action(window, "create_dir")->isEnabled());
    CHECK(waitFor([&] { return !statusLabel->text().isEmpty(); }));
    qInfo() << "The actual folder shows its usual status text:" << statusLabel->text();
    qInfo() << "Opening the configured Downloads path re-enabled file actions.";
    action(window, "edit_paste")->trigger();
    CHECK(waitFor([&] { return QFile::exists(fixture + "/Incoming/sentinel.txt"); }));

    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Left, Qt::AltModifier);
    CHECK(waitFor([&] { return visiblePage(window) == page; }));
    CHECK(waitFor([&] { return statusLabel->text().isEmpty(); }));
    CHECK(folders->isVisible() && action(window, "compact")->isChecked());
    CHECK(!action(window, "edit_paste")->isEnabled());
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Right, Qt::AltModifier);
    CHECK(waitFor([&] { return !visiblePage(window); }));

    auto *tabs = window->findChild<QTabWidget *>();
    CHECK(tabs);
    const int tabCount = tabs->count();
    QTest::mouseClick(places->viewport(), Qt::MiddleButton, Qt::NoModifier, firstRowCenter);
    CHECK(waitFor([&] { return tabs->count() == tabCount + 1; }));
    tabs->setCurrentIndex(tabs->count() - 1);
    CHECK(waitFor([&] { return visiblePage(window) != nullptr; }));
    CHECK(action(window, "compact")->isChecked());
    qInfo() << "Shortcuts, separate view preferences, Back/Forward, new tab, sorting, and file-operation boundaries passed.";

    if (qEnvironmentVariableIsSet("SOLID_FAKEHW")) {
        auto *usbDrives = visiblePage(window)->findChild<QListView *>("thisPcDrives");
        QModelIndex usb;
        for (int i = 0; i < usbDrives->model()->rowCount(usbDrives->rootIndex()); ++i) {
            auto index = usbDrives->model()->index(i, 0, usbDrives->rootIndex());
            if (index.data().toString().contains(QStringLiteral("This PC Test USB"))) {
                usb = index;
                break;
            }
        }
        CHECK(usb.isValid() && usb.siblingAtColumn(2).data().toString() == QStringLiteral("Not mounted"));
        usbDrives->setFocus();
        usbDrives->setCurrentIndex(usb);
        QTest::keyClick(usbDrives, Qt::Key_Return);
        CHECK(waitFor([&] { return !visiblePage(window) && window->windowTitle().contains(QStringLiteral("USB")); }));
        CHECK(waitFor([&] { return action(window, "create_dir")->isEnabled(); }));
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Left, Qt::AltModifier);
        CHECK(waitFor([&] { return visiblePage(window) != nullptr; }));
        usbDrives = visiblePage(window)->findChild<QListView *>("thisPcDrives");
        CHECK(waitFor([&] {
            for (int row = 0; row < usbDrives->model()->rowCount(usbDrives->rootIndex()); ++row) {
                const auto index = usbDrives->model()->index(row, 0, usbDrives->rootIndex());
                if (index.data().toString().contains(QStringLiteral("This PC Test USB"))) {
                    return !index.siblingAtColumn(1).data().toString().isEmpty();
                }
            }
            return false;
        }));
        qInfo() << "A simulated USB drive mounted on request, opened its target, and reported capacity.";
        if (qEnvironmentVariableIsSet("THIS_PC_TEST_FREE")) {
            const QColor blue(0x26a0da);
            const QColor red(0xda2626);
            const auto usbIndex = [usbDrives] {
                for (int row = 0; row < usbDrives->model()->rowCount(usbDrives->rootIndex()); ++row) {
                    const auto index = usbDrives->model()->index(row, 0, usbDrives->rootIndex());
                    if (index.data().toString().contains(QStringLiteral("This PC Test USB"))) {
                        return index;
                    }
                }
                return QModelIndex();
            };
            CHECK(waitFor([&] { return bandHeight(usbDrives, usbIndex(), blue) == 14; }));
            CHECK(bandHeight(usbDrives, usbIndex(), red) == 0);
            qputenv("THIS_PC_TEST_FREE", "999");
            QTest::keyClick(usbDrives, Qt::Key_F5);
            CHECK(waitFor([&] { return bandHeight(usbDrives, usbIndex(), red) == 14; }));
            CHECK(bandHeight(usbDrives, usbIndex(), blue) == 0);
            CHECK(hasRoundedFill(usbDrives, usbIndex(), red));
            CHECK(bandHeight(usbDrives, usbIndex(), QColor(0xb3b3b3)) == 0);
            CHECK(bandHeight(usbDrives, usbIndex(), QColor(0xa8a8a8)) > 0);
            qInfo() << "Rounded 14 px fill without a frame, blue at 10% free and red at 9.99% free.";

            QTest::keyClick(usbDrives, Qt::Key_1, Qt::ControlModifier);
            CHECK(waitFor([&] { return action(window, "icons")->isChecked() && bandHeight(usbDrives, usbIndex(), red) == 14; }));
            auto *currentFolders = visiblePage(window)->findChild<QListView *>("thisPcFolders");
            CHECK(waitFor([&] {
                const int last = currentFolders->model()->rowCount(currentFolders->rootIndex()) - 1;
                const auto index = currentFolders->model()->index(last, 0, currentFolders->rootIndex());
                return currentFolders->viewport()->rect().contains(currentFolders->visualRect(index))
                    && usbDrives->geometry().top() > currentFolders->geometry().bottom();
            }));

            QTest::keyClick(usbDrives, Qt::Key_3, Qt::ControlModifier);
            auto *usbDetails = visiblePage(window)->findChild<QTreeView *>("thisPcDetails");
            CHECK(waitFor([&] { return usbDetails->isVisible() && bandHeight(usbDetails, usbIndex().siblingAtColumn(3), red) == 14; }));
            qputenv("THIS_PC_TEST_FREE", "1000");
            QTest::keyClick(usbDetails, Qt::Key_F5);
            CHECK(waitFor([&] { return bandHeight(usbDetails, usbIndex().siblingAtColumn(3), blue) == 14; }));
            qInfo() << "Icons and Details also render the expected Windows fill colors.";
        }
    }
    return true;
}
}

int QApplication::exec()
{
    QTimer::singleShot(700, qApp, [] {
        for (auto *window : QApplication::topLevelWidgets()) {
            auto *dock = window->findChild<QDockWidget *>("placesDock");
            if (dock && dock->isVisible()) {
                QApplication::exit(verify(window, dock) ? 0 : 2);
                return;
            }
        }
        QApplication::exit(1);
    });
    const auto originalExec = reinterpret_cast<int (*)()>(dlsym(RTLD_NEXT, "_ZN12QApplication4execEv"));
    return originalExec();
}
