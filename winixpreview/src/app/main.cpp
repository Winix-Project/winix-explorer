// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef WINIXPREVIEW_EXPERIENCE_COLORS
#include <runtime.h>
#endif
#include <winixpreview/previewwidget.h>
#include <QApplication>
#include <QCommandLineParser>
#include <QFileDialog>
#include <QFileInfo>
#include <QMainWindow>
#include <QToolBar>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
#ifdef WINIXPREVIEW_EXPERIENCE_COLORS
    WinixExplorer::Colors::initialize();
#endif

    QCoreApplication::setApplicationName(QStringLiteral("winixpreview"));
    QGuiApplication::setDesktopFileName(QStringLiteral("org.winix.Preview"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Winix Preview"));
    QCoreApplication::setOrganizationName(QStringLiteral("Winix"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Isolated, extensible file previews"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("File or supported network URL to preview"));
    parser.process(app);
    QMainWindow window;
    window.setWindowTitle(QStringLiteral("Winix Preview"));
    window.resize(800, 900);
    auto preview = new WinixPreview::PreviewWidget(&window);
    window.setCentralWidget(preview);
    auto toolbar = window.addToolBar(QStringLiteral("File"));
    auto open = toolbar->addAction(QObject::tr("Open…"));
    QObject::connect(open, &QAction::triggered, &window, [&] {
        QStringList schemes{QStringLiteral("file")};
#if WINIXPREVIEW_WITH_KIO
        schemes << QStringLiteral("smb") << QStringLiteral("sftp");
#endif
        const QUrl url = QFileDialog::getOpenFileUrl(&window, QObject::tr("Preview a file"), {}, {}, nullptr, {}, schemes);
        if (!url.isEmpty()) {
            preview->setUrl(url);
        }
    });
    window.show();
    if (!parser.positionalArguments().isEmpty()) {
        const auto path = parser.positionalArguments().first();
        const QUrl url(path);
        if (path.contains(QLatin1String("://")) && (url.isLocalFile() || url.scheme() == QLatin1String("smb")
            || url.scheme() == QLatin1String("sftp"))) {
            preview->setUrl(url);
        } else {
            preview->setUrl(QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath()));
        }
    }
    return app.exec();
}
