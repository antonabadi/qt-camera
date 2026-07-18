QT += core gui widgets multimedia multimediawidgets

CONFIG += c++17 warn_on

TARGET = qamera
TEMPLATE = app

SOURCES += \
    src/main.cpp \
    src/mainwindow.cpp

HEADERS += \
    src/mainwindow.h

# Di KDE Plasma, dialog file native (KFileDialog) otomatis digunakan
# oleh QFileDialog tanpa konfigurasi tambahan.
