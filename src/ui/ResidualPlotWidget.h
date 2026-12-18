#pragma once

#include "core/CfdTypes.h"
#include <QCheckBox>
#include <QMap>
#include <QPushButton>
#include <QTableWidget>
#include <QVector>
#include <QWidget>

class QLabel;

namespace nstl::cfd {

class ResidualCanvas final : public QWidget {
    Q_OBJECT
public:
    explicit ResidualCanvas(QWidget* parent = nullptr);
    bool isZoomed() const { return m_zoomFirst >= 0; }
    void resetZoom();

signals:
    void zoomChanged();

public:

    void setData(const QVector<ResidualPoint>& data, double targetResidual,
                 const QMap<QString, bool>& visibleCurves, bool zoomLastHalf);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    QVector<ResidualPoint> m_data;
    double m_target = 1e-5;
    QMap<QString, bool> m_visible;
    bool m_zoomHalf = false;
    int m_hoverX = -1;
    int m_dragX = -1;

    QRect plotRect() const;
    void visibleRange(int& first, int& last) const;   // indices into m_data
    void zoomTo(int first, int last);
    int m_zoomFirst = -1; // -1: follow the whole history
    int m_zoomLast = -1;
};

class ResidualPlotWidget final : public QWidget {
    Q_OBJECT
public:
    explicit ResidualPlotWidget(QWidget* parent = nullptr);

    QString exportPlotImage(); // returns the file name, empty if cancelled
    void setResiduals(const QVector<ResidualPoint>& residuals, double targetResidual);

private:
    void refreshTable(const QVector<ResidualPoint>& residuals);

    ResidualCanvas* m_canvas = nullptr;
    QTableWidget* m_table = nullptr;
    QPushButton* m_btnPause = nullptr;
    QPushButton* m_btnZoom = nullptr;
    QLabel* m_iterLabel = nullptr;
    bool m_paused = false;
    bool m_zoomHalf = false;
    double m_target = 1e-5;
    QVector<ResidualPoint> m_latest;
    QVector<ResidualPoint> m_frozen;
    QMap<QString, bool> m_visible;
};

} // namespace nstl::cfd
