/**
 * @file main.cpp
 * @brief Titik masuk aplikasi Qamera — kamera sederhana berbasis Qt.
 *
 * Aplikasi ini ditujukan untuk Ubuntu dengan KDE Plasma.
 * Memerlukan modul Qt Multimedia dan plugin kamera sistem (V4L2/GStreamer).
 */

#include "mainwindow.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QApplication::setApplicationName(QStringLiteral("Qamera"));
    QApplication::setApplicationVersion(QStringLiteral("1.0.0"));
    QApplication::setOrganizationName(QStringLiteral("Qamera"));

    MainWindow window;
    window.show();

    return app.exec();
}
