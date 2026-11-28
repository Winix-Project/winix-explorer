#include <KFilePlacesModel>
#include <KUrlNavigator>

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QDockWidget>
#include <QLineEdit>
#include <QTest>
#include <QTimer>

#include <dlfcn.h>

static const QUrl thisPc(QStringLiteral("thispc:/"));

template <typename Predicate>
bool waitUntil(Predicate predicate)
{
    for (int attempt = 0; attempt < 100; ++attempt) {
        if (predicate()) {
            return true;
        }
        QTest::qWait(25);
    }
    return false;
}

static bool expectLocation(QWidget *window, KUrlNavigator *navigator, const QUrl &url, const char *step)
{
    const bool ok = waitUntil([&] {
        const auto *dashboard = window->findChild<QWidget *>(QStringLiteral("thisPcView"));
        return navigator->locationUrl().matches(url, QUrl::StripTrailingSlash)
            && (dashboard && dashboard->isVisible()) == (url == thisPc);
    });
    if (ok) {
        QTest::qWait(200);
        qInfo() << "PASS" << step << navigator->locationUrl();
        return true;
    }
    qCritical() << "FAIL" << step << navigator->locationUrl() << "expected" << url;
    return false;
}

static bool clickPlace(QAbstractItemView *places, const QUrl &url)
{
    auto *model = places->model();
    for (int row = 0; row < model->rowCount(); ++row) {
        const auto index = model->index(row, 0);
        if (index.data(KFilePlacesModel::UrlRole).toUrl() == url) {
            places->scrollTo(index);
            QTest::mouseClick(places->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(places->visualRect(index).center().x(), places->visualRect(index).bottom() - 6));
            return true;
        }
    }
    qCritical() << "Missing place" << url;
    return false;
}

static bool enterAddress(KUrlNavigator *navigator, const QString &text)
{
    navigator->setUrlEditable(true);
    auto *edit = navigator->findChild<QLineEdit *>();
    if (!edit) {
        qCritical() << "Missing address editor";
        return false;
    }
    edit->setText(text);
    QTest::keyClick(edit, Qt::Key_Return);
    return true;
}

static bool checkWindow(QWidget *window)
{
    window->resize(1100, 750);
    KUrlNavigator *navigator = nullptr;
    const auto navigators = window->findChildren<KUrlNavigator *>();
    for (auto *candidate : navigators) {
        if (candidate->isVisible()) {
            navigator = candidate;
            break;
        }
    }
    const auto *placesDock = window->findChild<QDockWidget *>(QStringLiteral("placesDock"));
    auto *places = placesDock ? qobject_cast<QAbstractItemView *>(placesDock->widget()) : nullptr;
    if (!navigator || !places) {
        qCritical() << "Missing visible navigator or Places";
        return false;
    }
    if (!expectLocation(window, navigator, thisPc, "startup")) {
        return false;
    }
    QAbstractButton *breadcrumb = nullptr;
    for (auto *button : navigator->findChildren<QAbstractButton *>()) {
        if (button->isVisible() && button->property("plainText").toString() == QStringLiteral("This PC")) {
            breadcrumb = button;
            break;
        }
    }
    if (!breadcrumb) {
        qCritical() << "Missing This PC breadcrumb";
        return false;
    }
    qInfo() << "PASS breadcrumb label";
    QTest::keyClick(breadcrumb, Qt::Key_Down);
    QTest::qWait(200);

    const QUrl home = QUrl::fromLocalFile(QDir::homePath());
    if (!clickPlace(places, home) || !expectLocation(window, navigator, home, "Places Home")
        || !clickPlace(places, thisPc) || !expectLocation(window, navigator, thisPc, "Places This PC")) {
        return false;
    }
    if (!QMetaObject::invokeMethod(window, "goBack") || !expectLocation(window, navigator, home, "back to Home")) {
        return false;
    }
    if (!QMetaObject::invokeMethod(window, "goForward") || !expectLocation(window, navigator, thisPc, "forward to This PC")) {
        return false;
    }
    if (qEnvironmentVariableIsSet("WINIXEXPLORER_TEST_ADDRESS_FROM_THIS_PC")) {
        if (!enterAddress(navigator, home.toLocalFile()) || !expectLocation(window, navigator, home, "address editor from This PC")) {
            return false;
        }
    } else {
        if (!QMetaObject::invokeMethod(window, "goBack") || !expectLocation(window, navigator, home, "back before address entry")) {
            return false;
        }
    }
    return enterAddress(navigator, thisPc.toString()) && expectLocation(window, navigator, thisPc, "address editor opens This PC");
}

int QApplication::exec()
{
    if (qEnvironmentVariableIntValue("WINIXEXPLORER_KIO_TEST_PID") == QCoreApplication::applicationPid()) {
        QTimer::singleShot(500, qApp, [] {
            for (auto *window : QApplication::topLevelWidgets()) {
                if (window->isVisible() && window->inherits("WinixExplorerMainWindow")) {
                    const bool ok = checkWindow(window);
                    QTest::qWait(500);
                    QApplication::exit(ok ? 0 : 1);
                    return;
                }
            }
            qCritical() << "Missing Winix Explorer window";
            QApplication::exit(1);
        });
    }
    const auto original = reinterpret_cast<int (*)()>(dlsym(RTLD_NEXT, "_ZN12QApplication4execEv"));
    return original();
}
