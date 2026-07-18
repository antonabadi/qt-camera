#include "mainwindow.h"

#include <algorithm>

#include <QCamera>
#include <QCameraInfo>
#include <QCameraViewfinder>
#include <QComboBox>
#include <QDateTime>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QVideoFrame>
#include <QVideoProbe>
#include <QWidget>

namespace {

/** Kualitas JPEG (0–100). Nilai 75 memberikan kompresi menengah. */
constexpr int kJpegQuality = 75;

/** Format string untuk menampilkan resolusi di combo box. */
QString resolutionLabel(const QSize &size)
{
    return QStringLiteral("%1 × %2").arg(size.width()).arg(size.height());
}

/** Mengurutkan resolusi dari terbesar ke terkecil. */
void sortResolutionsDescending(QList<QSize> &resolutions)
{
    std::sort(resolutions.begin(), resolutions.end(),
              [](const QSize &a, const QSize &b) {
                  return (a.width() * a.height()) > (b.width() * b.height());
              });
}

/** Menghapus resolusi duplikat. */
QList<QSize> uniqueResolutions(QList<QSize> resolutions)
{
    QSet<QString> seen;
    QList<QSize> unique;

    for (const QSize &size : resolutions) {
        if (!size.isValid() || size.width() <= 0 || size.height() <= 0) {
            continue;
        }

        const QString key = QStringLiteral("%1x%2").arg(size.width()).arg(size.height());
        if (seen.contains(key)) {
            continue;
        }

        seen.insert(key);
        unique.append(size);
    }

    sortResolutionsDescending(unique);
    return unique;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setupUi();
    setupCamera();
}

MainWindow::~MainWindow()
{
    if (m_camera) {
        m_camera->stop();
    }
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("Qamera"));
    setMinimumSize(240, 240);
    statusBar()->showMessage(QStringLiteral("Menginisialisasi kamera…"));

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);

    m_viewfinder = new QCameraViewfinder(central);
    m_viewfinder->setMinimumSize(240, 240);
    layout->addWidget(m_viewfinder, /*stretch=*/1);

    auto *controls = new QHBoxLayout();

    controls->addWidget(new QLabel(QStringLiteral("Resolusi:"), central));

    m_resolutionCombo = new QComboBox(central);
    m_resolutionCombo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_resolutionCombo->setEnabled(false);
    m_resolutionCombo->setToolTip(QStringLiteral("Pilih resolusi viewfinder kamera"));
    connect(m_resolutionCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onResolutionChanged);
    controls->addWidget(m_resolutionCombo, /*stretch=*/1);

    m_captureButton = new QPushButton(QStringLiteral("Capture"), central);
    m_captureButton->setEnabled(false);
    m_captureButton->setToolTip(QStringLiteral("Ambil gambar dari viewfinder"));
    connect(m_captureButton, &QPushButton::clicked,
            this, &MainWindow::onCaptureClicked);
    controls->addWidget(m_captureButton);

    layout->addLayout(controls);
    setCentralWidget(central);
}

void MainWindow::setupCamera()
{
    const QList<QCameraInfo> cameras = QCameraInfo::availableCameras();
    if (cameras.isEmpty()) {
        setStatusMessage(QStringLiteral("Kamera tidak ditemukan"));
        QMessageBox::critical(this,
                              QStringLiteral("Kamera Tidak Ditemukan"),
                              QStringLiteral("Tidak ada perangkat kamera yang terdeteksi.\n"
                                             "Pastikan kamera terhubung dan izin akses diberikan."));
        return;
    }

    const QCameraInfo cameraInfo = cameras.first();
    m_devicePath = cameraInfo.deviceName();

    m_camera = new QCamera(cameraInfo, this);
    m_camera->setViewfinder(m_viewfinder);

    connect(m_camera, &QCamera::statusChanged,
            this, &MainWindow::onCameraStatusChanged);
    connect(m_camera, QOverload<QCamera::Error>::of(&QCamera::error), this,
            [this](QCamera::Error /*error*/) {
        setStatusMessage(QStringLiteral("Error kamera: %1").arg(m_camera->errorString()));
        QMessageBox::warning(this,
                             QStringLiteral("Error Kamera"),
                             m_camera->errorString());
    });

    m_videoProbe = new QVideoProbe(this);
    if (m_videoProbe->setSource(m_camera)) {
        connect(m_videoProbe, &QVideoProbe::videoFrameProbed,
                this, &MainWindow::onVideoFrameProbed);
    } else {
        setStatusMessage(QStringLiteral("Peringatan: video probe gagal — capture mungkin tidak berfungsi"));
    }

    m_camera->start();
}

void MainWindow::onCameraStatusChanged(QCamera::Status status)
{
    if (status != QCamera::ActiveStatus) {
        if (status == QCamera::LoadedStatus) {
            setStatusMessage(QStringLiteral("Kamera dimuat, menunggu aktivasi…"));
        } else if (status == QCamera::UnloadedStatus) {
            setStatusMessage(QStringLiteral("Kamera tidak dimuat"));
        }
        return;
    }

    if (m_resolutionCombo->count() == 0) {
        populateResolutions();
    }

    m_captureButton->setEnabled(true);
    setStatusMessage(QStringLiteral("Kamera siap — pilih resolusi lalu tekan Capture"));
}

void MainWindow::onVideoFrameProbed(const QVideoFrame &frame)
{
    const QImage image = videoFrameToImage(frame);
    if (!image.isNull()) {
        m_latestFrame = image;
    }
}

void MainWindow::populateResolutions()
{
    m_resolutionCombo->blockSignals(true);
    m_resolutionCombo->clear();

    const QList<QSize> resolutions = querySupportedResolutions();
    for (const QSize &size : resolutions) {
        m_resolutionCombo->addItem(resolutionLabel(size), size);
    }

    m_resolutionCombo->blockSignals(false);
    m_resolutionCombo->setEnabled(m_resolutionCombo->count() > 0);

    if (m_resolutionCombo->count() == 0) {
        setStatusMessage(QStringLiteral("Resolusi tidak tersedia — periksa driver kamera"));
        return;
    }

    if (!m_resolutionApplied) {
        onResolutionChanged(0);
        m_resolutionApplied = true;
    }

    setStatusMessage(QStringLiteral("%1 resolusi tersedia").arg(m_resolutionCombo->count()));
}

QList<QSize> MainWindow::querySupportedResolutions() const
{
    QList<QSize> resolutions;

    if (m_camera) {
        resolutions.append(m_camera->supportedViewfinderResolutions());

        const QSize current = m_camera->viewfinderSettings().resolution();
        if (current.isValid()) {
            resolutions.append(current);
        }
    }

    resolutions.append(queryV4l2Resolutions(m_devicePath));
    return uniqueResolutions(resolutions);
}

QList<QSize> MainWindow::queryV4l2Resolutions(const QString &devicePath) const
{
    if (devicePath.isEmpty()) {
        return {};
    }

    QProcess process;
    process.start(QStringLiteral("v4l2-ctl"),
                  {QStringLiteral("-d"), devicePath, QStringLiteral("--list-formats-ext")});

    if (!process.waitForFinished(5000) || process.exitCode() != 0) {
        return {};
    }

    const QString output = QString::fromUtf8(process.readAllStandardOutput());
    static const QRegularExpression sizePattern(
        QStringLiteral(R"(Size: Discrete (\d+)x(\d+))"));

    QList<QSize> resolutions;
    auto it = sizePattern.globalMatch(output);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        resolutions.append(QSize(match.captured(1).toInt(), match.captured(2).toInt()));
    }

    return resolutions;
}

void MainWindow::applyResolution(const QSize &resolution)
{
    if (!m_camera || !resolution.isValid()) {
        return;
    }

    const QCamera::Status previousStatus = m_camera->status();
    if (previousStatus == QCamera::ActiveStatus) {
        m_camera->stop();
    }

    QCameraViewfinderSettings settings = m_camera->viewfinderSettings();
    settings.setResolution(resolution);
    m_camera->setViewfinderSettings(settings);

    if (previousStatus == QCamera::ActiveStatus) {
        m_camera->start();
    }

    setStatusMessage(QStringLiteral("Resolusi: %1").arg(resolutionLabel(resolution)));
}

void MainWindow::onResolutionChanged(int index)
{
    if (index < 0 || !m_camera) {
        return;
    }

    const QSize resolution = m_resolutionCombo->itemData(index).toSize();
    applyResolution(resolution);
}

void MainWindow::onCaptureClicked()
{
    setStatusMessage(QStringLiteral("Mengambil gambar…"));

    if (m_latestFrame.isNull()) {
        setStatusMessage(QStringLiteral("Capture gagal — belum ada frame dari kamera"));
        QMessageBox::warning(this,
                             QStringLiteral("Capture Gagal"),
                             QStringLiteral("Belum ada frame dari kamera.\n"
                                            "Tunggu sebentar hingga viewfinder tampil, lalu coba lagi."));
        return;
    }

    const QString picturesDir = QStandardPaths::writableLocation(
        QStandardPaths::PicturesLocation);

    const QString filePath = QFileDialog::getSaveFileName(
        this,
        QStringLiteral("Simpan Gambar"),
        picturesDir + QLatin1Char('/') + defaultFileName(),
        QStringLiteral("JPEG (*.jpg *.jpeg);;Semua File (*)"));

    if (filePath.isEmpty()) {
        setStatusMessage(QStringLiteral("Penyimpanan dibatalkan"));
        return;
    }

    if (!saveJpeg(m_latestFrame, filePath)) {
        setStatusMessage(QStringLiteral("Penyimpanan gagal"));
        QMessageBox::critical(this,
                              QStringLiteral("Penyimpanan Gagal"),
                              QStringLiteral("Tidak dapat menyimpan gambar ke:\n%1").arg(filePath));
        return;
    }

    const QString savedPath = filePath.endsWith(QStringLiteral(".jpg"), Qt::CaseInsensitive)
                                  || filePath.endsWith(QStringLiteral(".jpeg"), Qt::CaseInsensitive)
                              ? filePath
                              : filePath + QStringLiteral(".jpg");
    setStatusMessage(QStringLiteral("Gambar disimpan: %1").arg(savedPath));
}

QImage MainWindow::videoFrameToImage(const QVideoFrame &frame) const
{
    QVideoFrame clone(frame);
    if (!clone.isValid()) {
        return {};
    }

    if (!clone.map(QAbstractVideoBuffer::ReadOnly)) {
        return {};
    }

    QImage image = clone.image();
    clone.unmap();

    return image;
}

void MainWindow::setStatusMessage(const QString &message)
{
    statusBar()->showMessage(message, 5000);
}

bool MainWindow::saveJpeg(const QImage &image, const QString &filePath) const
{
    QString path = filePath;
    if (!path.endsWith(QStringLiteral(".jpg"), Qt::CaseInsensitive)
        && !path.endsWith(QStringLiteral(".jpeg"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".jpg");
    }

    return image.save(path, "JPEG", kJpegQuality);
}

QString MainWindow::defaultFileName() const
{
    return QStringLiteral("qamera_%1.jpg")
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")));
}
