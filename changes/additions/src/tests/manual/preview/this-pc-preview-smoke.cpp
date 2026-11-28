#include <QAction>
#include <QApplication>
#include <QDebug>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QListView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTest>
#include <QTimer>
#include <dlfcn.h>

namespace {
bool verifyPlaces(QWidget *window, QDockWidget *dock)
{
    auto *view = qobject_cast<QListView *>(dock->widget());
    if (!view || !view->model() || view->model()->rowCount() == 0)
        return false;

    const QRect viewport = view->viewport()->geometry();
    const auto firstRow = view->model()->index(0, 0);
    const QPoint firstRowCenter = view->visualRect(firstRow).center();
    qInfo() << "Places viewport:" << viewport << "dock:" << dock->size()
            << "first row:" << firstRow.data() << "scroll range:" << view->verticalScrollBar()->maximum();
    if (viewport.left() != 16 || view->indexAt(firstRowCenter) != firstRow)
        return false;
    if (!dock->grab().save(qEnvironmentVariable("PLACES_PROBE_IMAGE")))
        return false;

    const auto verifyPreview = qEnvironmentVariableIsSet("PLACES_PROBE_PREVIEW");
    if (verifyPreview) {
        auto *action = window->findChild<QAction *>("show_winixpreview_panel");
        auto *preview = window->findChild<QDockWidget *>("winixPreviewDock");
        if (!action || !preview || action->shortcut() != QKeySequence(Qt::Key_F8) || preview->isVisible()) {
            qInfo() << "F8 setup" << action << preview;
            return false;
        }
        window->activateWindow();
        QTest::qWait(50);
        QTest::keyClick(window, Qt::Key_F8);
        auto *text = preview->findChild<QPlainTextEdit *>("previewText");
        qInfo() << "F8 toggled" << preview->isVisible() << text;
        if (!preview->isVisible() || !text)
            return false;
        QElapsedTimer timer;
        timer.start();
        while (!text->toPlainText().contains("Winix Explorer plus Places verification") && timer.elapsed() < 12000)
            QTest::qWait(100);
        if (!text->toPlainText().contains("Winix Explorer plus Places verification")) {
            qInfo() << "Preview text" << text->toPlainText().left(180);
            for (auto *label : preview->findChildren<QLabel *>()) {
                if (label->isVisible()) qInfo() << "Preview label" << label->text();
            }
            return false;
        }
        QTest::keyClick(window, Qt::Key_F8);
        if (preview->isVisible())
            return false;
        qInfo() << "F8 opened Quick Preview, rendered the selected text, and hid the panel.";
    }

    QSignalSpy clicked(view, &QAbstractItemView::clicked);
    const QRect firstRowRect = view->visualRect(firstRow);
    const QPoint clickPoint(firstRowRect.center().x(), firstRowRect.bottom() - 8);
    QTest::mousePress(view->viewport(), Qt::LeftButton, Qt::NoModifier, clickPoint);
    QTest::qWait(125);
    QTest::mouseRelease(view->viewport(), Qt::LeftButton, Qt::NoModifier, clickPoint);
    QTest::qWait(125);
    qInfo() << "Places clicks:" << clicked.count() << "at" << clickPoint;
    if (clicked.count() != 1 || clicked.at(0).at(0).value<QModelIndex>() != firstRow)
        return false;
    auto *scrollbar = view->verticalScrollBar();
    if (scrollbar->maximum() > 0) {
        scrollbar->setValue(scrollbar->maximum());
        if (scrollbar->value() == 0 || view->viewport()->x() != 16)
            return false;
    }
    qInfo() << "Places row hit-testing, click, and viewport inset passed.";
    return true;
}
}

int QApplication::exec()
{
    QTimer::singleShot(700, qApp, [] {
        for (auto *window : QApplication::topLevelWidgets()) {
            auto *dock = window->findChild<QDockWidget *>("placesDock");
            if (dock && dock->isVisible()) {
                QApplication::exit(verifyPlaces(window, dock) ? 0 : 2);
                return;
            }
        }
        QApplication::exit(1);
    });
    const auto originalExec = reinterpret_cast<int (*)()>(dlsym(RTLD_NEXT, "_ZN12QApplication4execEv"));
    return originalExec();
}
