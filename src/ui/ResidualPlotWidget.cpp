#include "ResidualPlotWidget.h"
#include "IconFactory.h"
#include "Theme.h"
#include "UiKit.h"
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <QTextStream>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace nstl::cfd {

namespace {
struct SeriesDef {
    QString key;
    QString label;
    QColor color;
};

const QVector<SeriesDef>& residualSeriesDefs() {
    static const QVector<SeriesDef> defs = {
        {"continuity", "Continuity", QColor("#2563eb")},
        {"velocityX", "Velocity X", QColor("#dc2626")},
        {"velocityY", "Velocity Y", QColor("#16a34a")},
        {"velocityZ", "Velocity Z", QColor("#9333ea")},
        {"pressure", "Pressure", QColor("#ea580c")},
        {"temperature", "Temperature", QColor("#0891b2")},
        {"energy", "Energy", QColor("#ca8a04")},
        {"k", "Turb. k", QColor("#db2777")},
        {"epsilon", "Epsilon", QColor("#4f46e5")},
        {"omega", "Omega", QColor("#0d9488")},
    };
    return defs;
}

// Same hue in both themes, lifted on the dark canvas for contrast.
QColor seriesColor(const SeriesDef& s) { return Theme::isDark() ? s.color.lighter(145) : s.color; }

double extractResidual(const ResidualPoint& pt, const QString& key, bool* ok = nullptr) {
    if (ok) *ok = true;
    if (key == "continuity") return pt.continuity;
    if (key == "velocityX") return pt.velocityX;
    if (key == "velocityY") return pt.velocityY;
    if (key == "velocityZ") return pt.velocityZ;
    if (key == "pressure") return pt.pressure;
    if (key == "temperature") { if (ok) *ok = pt.hasThermal; return pt.temperature; }
    if (key == "energy") { if (ok) *ok = pt.hasThermal; return pt.energy; }
    if (key == "k") { if (ok) *ok = pt.hasTurbulence; return pt.k; }
    if (key == "epsilon") { if (ok) *ok = pt.hasTurbulence; return pt.epsilon; }
    if (key == "omega") { if (ok) *ok = pt.hasTurbulence; return pt.omega; }
    return 1.0;
}
} // namespace

ResidualCanvas::ResidualCanvas(QWidget* parent) : QWidget(parent) {
    setMinimumSize(300, 120);
    setMouseTracking(true);
}

void ResidualCanvas::setData(const QVector<ResidualPoint>& data, double targetResidual,
                             const QMap<QString, bool>& visibleCurves, bool zoomLastHalf) {
    m_data = data;
    m_target = targetResidual;
    m_visible = visibleCurves;
    m_zoomHalf = zoomLastHalf;
    update();
}

QRect ResidualCanvas::plotRect() const { return QRect(48, 8, width() - 60, height() - 32); }

void ResidualCanvas::visibleRange(int& first, int& last) const {
    const int n = static_cast<int>(m_data.size());
    last = n - 1;
    first = (m_zoomHalf && n > 10) ? n / 2 : 0;
    if (m_zoomFirst >= 0 && m_zoomFirst < n - 1) {
        first = m_zoomFirst;
        last = std::clamp(m_zoomLast, first + 1, n - 1);
    }
}

void ResidualCanvas::zoomTo(int first, int last) {
    const int n = static_cast<int>(m_data.size());
    first = std::clamp(first, 0, std::max(0, n - 3));
    last = std::clamp(last, first + 2, std::max(first + 2, n - 1));
    if (first == 0 && last >= n - 1) m_zoomFirst = m_zoomLast = -1;
    else { m_zoomFirst = first; m_zoomLast = last; }
    emit zoomChanged();
    update();
}

void ResidualCanvas::resetZoom() {
    m_zoomFirst = m_zoomLast = -1;
    emit zoomChanged();
    update();
}

void ResidualCanvas::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && plotRect().contains(event->pos()) && m_data.size() > 3) m_dragX = event->pos().x();
}

void ResidualCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (m_dragX < 0) return;
    const QRect r = plotRect();
    const int a = std::clamp(std::min(m_dragX, event->pos().x()), r.left(), r.right());
    const int b = std::clamp(std::max(m_dragX, event->pos().x()), r.left(), r.right());
    m_dragX = -1;
    if (b - a > 8) {
        int first = 0, last = 0;
        visibleRange(first, last);
        const double span = last - first;
        zoomTo(first + static_cast<int>(span * (a - r.left()) / r.width()), first + static_cast<int>(std::ceil(span * (b - r.left()) / r.width())));
    }
    update();
}

void ResidualCanvas::mouseDoubleClickEvent(QMouseEvent*) { resetZoom(); }

void ResidualCanvas::wheelEvent(QWheelEvent* event) {
    if (m_data.size() < 4 || event->angleDelta().y() == 0) return;
    int first = 0, last = 0;
    visibleRange(first, last);
    const QRect r = plotRect();
    const double at = std::clamp((event->position().x() - r.left()) / r.width(), 0.0, 1.0);
    const double span = last - first, next = span * (event->angleDelta().y() > 0 ? 0.8 : 1.25);
    const double centre = first + span * at;
    zoomTo(static_cast<int>(std::floor(centre - next * at)), static_cast<int>(std::ceil(centre + next * (1.0 - at))));
}

void ResidualCanvas::mouseMoveEvent(QMouseEvent* event) {
    m_hoverX = event->pos().x();
    update();
}

void ResidualCanvas::leaveEvent(QEvent*) {
    m_hoverX = -1;
    update();
}

void ResidualCanvas::paintEvent(QPaintEvent*) {
    const auto& c = Theme::colors();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    Theme::paintGlassCard(p, QRectF(rect()).adjusted(1.0, 1.0, -1.0, -3.0), 10.0, false, c.glassField);

    const QRect plotRect = this->plotRect();
    if (plotRect.width() < 20 || plotRect.height() < 20) return;

    // Log10 range: 1e-8 to 1e0
    const double logMin = -8.0;
    const double logMax = 0.0;
    auto yForVal = [&](double v) {
        const double lv = std::clamp(std::log10(std::max(1e-10, v)), logMin, logMax);
        return plotRect.bottom() - (lv - logMin) / (logMax - logMin) * plotRect.height();
    };

    p.setFont(Theme::monoFont(8.0));
    for (int exp = -8; exp <= 0; exp += 2) {
        const double y = yForVal(std::pow(10.0, exp));
        p.setPen(QPen(c.border, 1.0));
        p.drawLine(QPointF(plotRect.left(), y), QPointF(plotRect.right(), y));
        p.setPen(c.muted);
        p.drawText(QRectF(0, y - 8, 42, 16), Qt::AlignRight | Qt::AlignVCenter, exp == 0 ? QString("1") : QString("1e%1").arg(exp));
    }

    // Convergence target
    const double targetY = yForVal(m_target);
    p.setPen(QPen(c.error, 1.2, Qt::DashLine));
    p.drawLine(QPointF(plotRect.left(), targetY), QPointF(plotRect.right(), targetY));
    p.drawText(QRectF(plotRect.left() + 6, targetY - 16, 200, 15), Qt::AlignLeft | Qt::AlignVCenter,
               QString("target %1").arg(m_target, 0, 'g', 3));

    if (m_data.isEmpty()) {
        p.setPen(c.muted);
        p.setFont(Theme::uiFont(9.5));
        p.drawText(plotRect, Qt::AlignCenter, "No simulated residual data yet. Click Run (Sim).");
        return;
    }

    p.setPen(c.muted);
    p.setFont(Theme::uiFont(8.5, true));
    p.drawText(plotRect.adjusted(0, 0, -8, -4), Qt::AlignBottom | Qt::AlignRight, "SIMULATED DATA");
    p.setFont(Theme::monoFont(8.0));
    int startIdx = 0, endIdx = 0;
    visibleRange(startIdx, endIdx);
    const int minIter = m_data[startIdx].iteration;
    const int maxIter = std::max(minIter + 1, m_data[endIdx].iteration);
    auto xForIter = [&](int iter) {
        return plotRect.left() + static_cast<double>(iter - minIter) / (maxIter - minIter) * plotRect.width();
    };

    for (const auto& s : residualSeriesDefs()) {
        if (!m_visible.value(s.key, true)) continue;
        QPolygonF line;
        for (int i = startIdx; i <= endIdx; ++i) {
            bool ok = false;
            const double val = extractResidual(m_data[i], s.key, &ok);
            if (ok) line << QPointF(xForIter(m_data[i].iteration), yForVal(val));
        }
        p.setPen(QPen(seriesColor(s), 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(line);
    }

    p.setPen(c.muted);
    const int ticks = std::clamp(plotRect.width() / 110, 2, 8);
    for (int t = 0; t <= ticks; ++t) {
        const int iter = minIter + (maxIter - minIter) * t / ticks;
        const auto align = t == 0 ? Qt::AlignLeft : (t == ticks ? Qt::AlignRight : Qt::AlignHCenter);
        const double x = xForIter(iter);
        const double left = t == 0 ? x : (t == ticks ? x - 90 : x - 45);
        p.drawText(QRectF(left, plotRect.bottom() + 4, 90, 16), align | Qt::AlignVCenter,
                   t == 0 ? QString("iter %1").arg(iter) : QString::number(iter));
    }

    if (m_dragX >= 0 && m_hoverX >= 0) {
        QColor band = c.accent;
        band.setAlpha(45);
        p.fillRect(QRect(QPoint(std::min(m_dragX, m_hoverX), plotRect.top()), QPoint(std::max(m_dragX, m_hoverX), plotRect.bottom())), band);
    }

    // Hover read-out
    if (m_hoverX >= plotRect.left() && m_hoverX <= plotRect.right()) {
        const double frac = double(m_hoverX - plotRect.left()) / plotRect.width();
        const int span = endIdx - startIdx;
        const int idx = startIdx + static_cast<int>(std::lround(frac * span));
        const auto& pt = m_data[idx];
        const double x = xForIter(pt.iteration);
        p.setPen(QPen(c.borderStrong, 1.0));
        p.drawLine(QPointF(x, plotRect.top()), QPointF(x, plotRect.bottom()));
        QVector<QPair<QString, QColor>> rows = {{QString("Iteration %1").arg(pt.iteration), c.text}};
        for (const auto& s : residualSeriesDefs()) {
            bool ok = false;
            const double v = extractResidual(pt, s.key, &ok);
            if (ok && m_visible.value(s.key, true)) rows.push_back({QString("%1 %2").arg(s.label, -11).arg(v, 0, 'e', 2), seriesColor(s)});
        }
        const int lh = 14;
        const QSize box(p.fontMetrics().horizontalAdvance(QString(20, '0')) + 16, static_cast<int>(rows.size()) * lh + 8);
        int bx = static_cast<int>(x) + 10;
        if (bx + box.width() > plotRect.right()) bx = static_cast<int>(x) - 10 - box.width();
        const QRect b(QPoint(bx, plotRect.top() + 2), box);
        Theme::paintGlassCard(p, b, 7.0, true);
        for (int i = 0; i < rows.size(); ++i) {
            p.setPen(rows[i].second);
            p.drawText(b.left() + 8, b.top() + 14 + i * lh, rows[i].first);
        }
    }
}

ResidualPlotWidget::ResidualPlotWidget(QWidget* parent) : QWidget(parent) {
    for (const auto& s : residualSeriesDefs()) {
        m_visible[s.key] = (s.key != "velocityZ" && s.key != "energy");
    }

    auto* mainLay = new QHBoxLayout(this);
    mainLay->setContentsMargins(8, 6, 8, 6);
    mainLay->setSpacing(8);

    auto* leftCol = new QVBoxLayout();
    auto* topBar = new QHBoxLayout();
    auto* lbl = new QLabel("Simulated", this);
    lbl->setProperty("role", "heading");
    lbl->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    lbl->setToolTip("Simulated residuals on a logarithmic scale. Demonstration data, no solver was run.");
    m_btnPause = new QPushButton(IconFactory::icon("pause"), "Pause", this);
    m_btnPause->setToolTip("Freeze or continue the plot; the run is not affected");
    m_btnZoom = new QPushButton(IconFactory::icon("zoom"), "Last 50%", this);
    m_btnZoom->setToolTip("Zoom to the last half of the history, or reset the zoom");
    auto* btnCsv = new QPushButton(IconFactory::icon("csv"), "CSV", this);
    btnCsv->setToolTip("Export simulated residual data as CSV");
    auto* btnPng = new QPushButton(IconFactory::icon("camera"), "PNG", this);
    btnPng->setToolTip("Export the plot as an image");

    topBar->addWidget(lbl, 1);
    m_iterLabel = new QLabel("Iteration —", this);
    topBar->addWidget(m_iterLabel);
    topBar->addWidget(m_btnPause);
    topBar->addWidget(m_btnZoom);
    topBar->addWidget(btnCsv);
    topBar->addWidget(btnPng);

    m_canvas = new ResidualCanvas(this);
    m_canvas->setToolTip("Drag across the plot to zoom, scroll to zoom at the pointer, double-click to reset");
    leftCol->addLayout(topBar);
    leftCol->addWidget(m_canvas, 1);

    m_table = new QTableWidget(static_cast<int>(residualSeriesDefs().size()), 3, this);
    UiKit::prepareTable(m_table);
    m_table->verticalHeader()->setDefaultSectionSize(22);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_table->setFixedWidth(250);
    m_table->setHorizontalHeaderLabels({"Show", "Variable", "Value"});
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setColumnWidth(0, 46);
    m_table->setColumnWidth(1, 110);

    for (int r = 0; r < residualSeriesDefs().size(); ++r) {
        const auto& s = residualSeriesDefs()[r];
        auto* chk = new QCheckBox(this);
        chk->setChecked(m_visible[s.key]);
        chk->setStyleSheet("margin-left: 14px;");
        m_table->setCellWidget(r, 0, chk);

        auto* nameItem = new QTableWidgetItem(s.label);
        QPixmap swatch(10, 10);
        swatch.fill(s.color);
        nameItem->setIcon(QIcon(swatch));
        nameItem->setFlags(Qt::ItemIsEnabled);
        m_table->setItem(r, 1, nameItem);

        auto* valItem = new QTableWidgetItem("—");
        valItem->setFlags(Qt::ItemIsEnabled);
        m_table->setItem(r, 2, valItem);

        connect(chk, &QCheckBox::toggled, this, [this, key = s.key](bool on) {
            m_visible[key] = on;
            m_canvas->setData(m_paused ? m_frozen : m_latest, m_target, m_visible, m_zoomHalf);
        });
    }

    mainLay->addLayout(leftCol, 1);
    mainLay->addWidget(m_table);

    connect(m_btnPause, &QPushButton::clicked, this, [this]() {
        m_paused = !m_paused;
        if (m_paused) m_frozen = m_latest;
        m_btnPause->setText(m_paused ? "Resume" : "Pause");
        m_btnPause->setIcon(IconFactory::icon(m_paused ? "resume" : "pause"));
        m_canvas->setData(m_paused ? m_frozen : m_latest, m_target, m_visible, m_zoomHalf);
    });
    auto syncZoomButton = [this]() {
        const bool zoomed = m_zoomHalf || m_canvas->isZoomed();
        m_btnZoom->setText(zoomed ? "Reset Zoom" : "Last 50%");
    };
    connect(m_canvas, &ResidualCanvas::zoomChanged, this, syncZoomButton);
    connect(m_btnZoom, &QPushButton::clicked, this, [this, syncZoomButton]() {
        if (m_zoomHalf || m_canvas->isZoomed()) {
            m_zoomHalf = false;
            m_canvas->resetZoom();
        } else {
            m_zoomHalf = true;
        }
        syncZoomButton();
        m_canvas->setData(m_paused ? m_frozen : m_latest, m_target, m_visible, m_zoomHalf);
    });
    connect(btnCsv, &QPushButton::clicked, this, [this]() {
        if (m_latest.isEmpty()) return;
        const QString file = QFileDialog::getSaveFileName(this, "Export Simulated Residuals CSV",
                                                          "simulated_residuals.csv", "CSV (*.csv)");
        if (file.isEmpty()) return;
        QFile f(file);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            QTextStream out(&f);
            out << "# NSTL CFD SIMULATED RESIDUAL DATA\n";
            out << "iteration,time";
            for (const auto& d : residualSeriesDefs()) out << "," << d.key;
            out << "\n";
            for (const auto& pt : m_latest) {
                out << pt.iteration << "," << pt.time;
                for (const auto& d : residualSeriesDefs()) {
                    bool ok = false;
                    const double v = extractResidual(pt, d.key, &ok);
                    out << ",";
                    if (ok) out << v; // variables that were not solved stay empty
                }
                out << "\n";
            }
        }
    });
    connect(btnPng, &QPushButton::clicked, this, [this]() { exportPlotImage(); });
}

QString ResidualPlotWidget::exportPlotImage() {
    const QString file = QFileDialog::getSaveFileName(this, "Export Residual Plot PNG", "simulated_residuals.png", "PNG (*.png)");
    if (file.isEmpty()) return {};
    // Drawn at a fixed size, so it also works while the tab is hidden or small.
    ResidualCanvas canvas;
    canvas.resize(1200, 600);
    canvas.setData(m_paused ? m_frozen : m_latest, m_target, m_visible, m_zoomHalf);
    return canvas.grab().save(file) ? file : QString();
}

void ResidualPlotWidget::setResiduals(const QVector<ResidualPoint>& residuals, double targetResidual) {
    if (residuals.size() < m_latest.size() && m_canvas->isZoomed()) m_canvas->resetZoom(); // a new run has started
    m_latest = residuals;
    m_iterLabel->setText(residuals.isEmpty() ? QString("Iteration —") : QString("Iteration %1").arg(residuals.last().iteration));
    m_target = targetResidual;
    if (!m_paused) {
        m_canvas->setData(m_latest, m_target, m_visible, m_zoomHalf);
    }
    refreshTable(residuals);
}

void ResidualPlotWidget::refreshTable(const QVector<ResidualPoint>& residuals) {
    if (residuals.isEmpty()) {
        for (int r = 0; r < m_table->rowCount(); ++r) m_table->item(r, 2)->setText("—");
        return;
    }
    const auto& last = residuals.last();
    for (int r = 0; r < residualSeriesDefs().size(); ++r) {
        bool ok = false;
        const double val = extractResidual(last, residualSeriesDefs()[r].key, &ok);
        m_table->item(r, 2)->setText(ok ? QString::number(val, 'e', 2) : "—");
    }
}

} // namespace nstl::cfd
