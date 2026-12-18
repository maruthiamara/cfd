#include "BenchmarkChartWidget.h"
#include "Theme.h"
#include <QPainter>
#include <algorithm>

namespace nstl::cfd {

BenchmarkChartWidget::BenchmarkChartWidget(QWidget* parent) : QWidget(parent) {
    setMinimumHeight(180);
}

void BenchmarkChartWidget::setBenchmark(const BenchmarkCase& bm) {
    m_bm = bm;
    update();
}

void BenchmarkChartWidget::paintEvent(QPaintEvent*) {
    const auto& c = Theme::colors();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    Theme::paintGlassCard(p, QRectF(rect()).adjusted(1.0, 1.0, -1.0, -3.0), 10.0, false, c.glassField);

    const QRect r(50, 34, width() - 62, height() - 58);
    if (r.width() < 20 || r.height() < 20 || m_bm.profilePoints.isEmpty()) return;

    double minX = m_bm.profilePoints[0].coordinate, maxX = minX;
    double minY = m_bm.profilePoints[0].reference, maxY = minY;
    for (const auto& pt : m_bm.profilePoints) {
        minX = std::min(minX, pt.coordinate);
        maxX = std::max(maxX, pt.coordinate);
        minY = std::min({minY, pt.reference, pt.simulated});
        maxY = std::max({maxY, pt.reference, pt.simulated});
    }
    const double spanX = std::max(1e-6, maxX - minX);
    const double spanY = std::max(1e-6, maxY - minY);
    auto mapPt = [&](double x, double y) {
        return QPointF(r.left() + ((x - minX) / spanX) * r.width(), r.bottom() - ((y - minY) / spanY) * r.height());
    };

    p.setFont(Theme::monoFont(7.5));
    for (int i = 0; i <= 4; ++i) {
        const double y = r.bottom() - r.height() * i / 4.0;
        p.setPen(QPen(c.border, 1.0));
        p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
        p.setPen(c.muted);
        p.drawText(QRectF(0, y - 8, 44, 16), Qt::AlignRight | Qt::AlignVCenter, QString::number(minY + spanY * i / 4.0, 'g', 3));
    }
    for (int i = 0; i <= 2; ++i) {
        const double x = r.left() + r.width() * i / 2.0;
        const auto align = i == 0 ? Qt::AlignLeft : (i == 2 ? Qt::AlignRight : Qt::AlignHCenter);
        p.drawText(QRectF(i == 0 ? x : (i == 2 ? x - 60 : x - 30), r.bottom() + 4, 60, 16), align, QString::number(minX + spanX * i / 2.0, 'g', 3));
    }

    const QPen refPen(c.text, 2.0);
    const QPen simPen(c.highlight, 2.0, Qt::DashLine);
    QPolygonF ref, sim;
    for (const auto& pt : m_bm.profilePoints) {
        ref << mapPt(pt.coordinate, pt.reference);
        sim << mapPt(pt.coordinate, pt.simulated);
    }
    p.setPen(refPen);
    p.drawPolyline(ref);
    p.setPen(simPen);
    p.drawPolyline(sim);
    p.setPen(QPen(c.highlight, 1.5));
    p.setBrush(c.field);
    for (const auto& pt : sim) p.drawEllipse(pt, 3, 3);

    p.setFont(Theme::uiFont(8.5));
    p.setPen(refPen);
    p.drawLine(r.left(), 15, r.left() + 22, 15);
    p.setPen(c.text);
    p.drawText(r.left() + 28, 19, "Reference");
    const int x2 = r.left() + 40 + p.fontMetrics().horizontalAdvance("Reference");
    p.setPen(simPen);
    p.drawLine(x2, 15, x2 + 22, 15);
    p.setPen(c.text);
    p.drawText(x2 + 28, 19, "Demo simulation");
}

} // namespace nstl::cfd
