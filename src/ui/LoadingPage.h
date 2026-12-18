#pragma once

#include <QElapsedTimer>
#include <QString>
#include <QTimer>
#include <QWidget>

namespace nstl::cfd {

// Frameless glassmorphism startup loading page shown while the workbench initializes.
class LoadingPage final : public QWidget {
    Q_OBJECT
public:
    explicit LoadingPage(QWidget* parent = nullptr);

    void start();
    void setProgress(double progress, const QString& statusText);

signals:
    void prepareWorkbench();
    void readyToLaunch();

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    void onTick();

    QTimer* m_timer = nullptr;
    QElapsedTimer m_elapsed;
    double m_progress = 0.0;
    double m_targetProgress = 0.0;
    double m_phase = 0.0;
    int m_stageIndex = 0;
    bool m_workbenchPrepared = false;
    bool m_launchEmitted = false;
    QString m_statusText = "Starting NSTL CFD...";
};

} // namespace nstl::cfd
