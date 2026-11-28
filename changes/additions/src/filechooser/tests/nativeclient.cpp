// SPDX-License-Identifier: GPL-2.0-or-later
#include <QApplication>
#include <QFileDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <QTimer>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    if (argc != 3) return 2;
    const QString operation = QString::fromLocal8Bit(argv[1]);
    const QString folder = QString::fromLocal8Bit(argv[2]);
    QTimer::singleShot(500, &app, [&] {
        QString selected;
        if (operation == QLatin1String("save")) selected = QFileDialog::getSaveFileName(nullptr, QStringLiteral("Qt save"), folder + QStringLiteral("/new.txt"), QStringLiteral("Text (*.txt)"));
        else if (operation == QLatin1String("directory")) selected = QFileDialog::getExistingDirectory(nullptr, QStringLiteral("Qt folder"), folder);
        else selected = QFileDialog::getOpenFileName(nullptr, QStringLiteral("Qt open"), folder, QStringLiteral("Text (*.txt)"));
        QTextStream(stdout) << QJsonDocument(QJsonObject{{QStringLiteral("selected"), selected}}).toJson(QJsonDocument::Compact) << Qt::endl;
        app.quit();
    });
    return app.exec();
}
