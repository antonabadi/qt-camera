#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QCamera>
#include <QImage>
#include <QMainWindow>
#include <QSize>

class QCameraInfo;
class QCameraViewfinder;
class QComboBox;
class QPushButton;
class QVideoProbe;
class QVideoFrame;

/**
 * @brief Jendela utama aplikasi kamera sederhana.
 *
 * Menyediakan viewfinder kamera, pemilihan resolusi, dan tombol
 * capture. Gambar disimpan sebagai JPEG dengan kualitas menengah
 * setelah pengguna memilih lokasi penyimpanan.
 */
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    /** Memuat resolusi setelah kamera benar-benar aktif. */
    void onCameraStatusChanged(QCamera::Status status);

    /** Menyimpan frame terbaru dari aliran video kamera. */
    void onVideoFrameProbed(const QVideoFrame &frame);

    /** Memperbarui resolusi viewfinder sesuai pilihan combo box. */
    void onResolutionChanged(int index);

    /** Mengambil frame terbaru dan membuka dialog penyimpanan. */
    void onCaptureClicked();

private:
    /** Menginisialisasi antarmuka pengguna. */
    void setupUi();

    /** Mendeteksi dan mengonfigurasi perangkat kamera default. */
    void setupCamera();

    /** Mengisi combo box dengan resolusi yang didukung kamera. */
    void populateResolutions();

    /**
     * Mengumpulkan resolusi dari API Qt dan fallback v4l2 (Ubuntu).
     * Backend GStreamer sering mengembalikan daftar kosong dari API Qt.
     */
    QList<QSize> querySupportedResolutions() const;

    /** Fallback: membaca resolusi via v4l2-ctl di Ubuntu/Linux. */
    QList<QSize> queryV4l2Resolutions(const QString &devicePath) const;

    /** Menerapkan resolusi viewfinder ke kamera. */
    void applyResolution(const QSize &resolution);

    /** Mengonversi QVideoFrame ke QImage. */
    QImage videoFrameToImage(const QVideoFrame &frame) const;

    /** Menampilkan pesan di status bar. */
    void setStatusMessage(const QString &message);

    /** Menyimpan @p image ke @p filePath sebagai JPEG kualitas menengah. */
    bool saveJpeg(const QImage &image, const QString &filePath) const;

    /** Menghasilkan nama file default berbasis timestamp. */
    QString defaultFileName() const;

    QCamera *m_camera = nullptr;
    QCameraViewfinder *m_viewfinder = nullptr;
    QVideoProbe *m_videoProbe = nullptr;
    QComboBox *m_resolutionCombo = nullptr;
    QPushButton *m_captureButton = nullptr;

    QString m_devicePath;
    QImage m_latestFrame;
    bool m_resolutionApplied = false;
};

#endif // MAINWINDOW_H
