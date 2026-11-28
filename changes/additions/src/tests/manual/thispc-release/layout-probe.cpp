#include <QApplication>
#include <QSplitter>
#include <QTimer>
#include <QToolBar>
#include <dlfcn.h>

int QApplication::exec()
{
    if (qEnvironmentVariableIntValue("WINIXEXPLORER_LAYOUT_PROBE_PID") == QCoreApplication::applicationPid()) {
        QTimer::singleShot(850, qApp, [] {
            for (auto *window : topLevelWidgets()) {
                if (!window->isVisible() || !window->inherits("WinixExplorerMainWindow"))
                    continue;
                auto *toolbar = window->findChild<QToolBar *>(QStringLiteral("mainToolBar"));
                if (!toolbar)
                    continue;
                const auto report = [window, toolbar] {
                    for (auto *splitter : toolbar->findChildren<QSplitter *>()) {
                        qInfo() << "NAV" << window->size() << splitter->isVisible() << splitter->minimumSizeHint() << splitter->sizeHint();
                    }
                };
                window->resize(533, 533);
                QTimer::singleShot(250, window, [window, report] {
                    report();
                    window->resize(1100, 750);
                    QTimer::singleShot(250, window, [report] {
                        report();
                        QApplication::exit();
                    });
                });
                return;
            }
            QApplication::exit(1);
        });
    }
    const auto original = reinterpret_cast<int (*)()>(dlsym(RTLD_NEXT, "_ZN12QApplication4execEv"));
    return original();
}
