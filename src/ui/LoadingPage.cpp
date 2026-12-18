#include "LoadingPage.h"
#include "Theme.h"
#include <QApplication>
#include <QGuiApplication>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QScreen>
#include <algorithm>
#include <array>
#include <cmath>

namespace nstl::cfd {

namespace {
struct Stage {
    int elapsedMs;
    double progress;
    const char* text;
};

constexpr std::array<Stage, 5> kStages = {{
    {0, 0.18, "Applying glassmorphism theme..."},
    {260, 0.42, "Loading solver capability registry..."},
    {520, 0.72, "Initializing 3D OpenGL viewport & modules..."},
    {860, 0.94, "Restoring simulation workspace..."},
    {1120, 1.00, "Workbench ready"},
}};
} // namespace

LoadingPage::LoadingPage(QWidget* parent)
    : QWidget(parent, Qt::SplashScreen | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint),
      m_timer(new QTimer(this)) {
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(580, 356);

    m_timer->setInterval(16);
    connect(m_timer, &QTimer::timeout, this, &LoadingPage::onTick);
}

void LoadingPage::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    if (const QScreen* screen = QGuiApplication::primaryScreen()) {
        const QRect avail = screen->availableGeometry();
        move(avail.center() - rect().center());
    }
}

void LoadingPage::start() {
    m_stageIndex = 0;
    m_progress = 0.04;
    m_targetProgress = kStages[0].progress;
    m_statusText = QString::fromUtf8(kStages[0].text);
    m_workbenchPrepared = false;
    m_launchEmitted = false;
    m_elapsed.restart();
    show();
    raise();
    m_timer->start();
}

void LoadingPage::setProgress(double progress, const QString& statusText) {
    m_targetProgress = std::clamp(progress, 0.0, 1.0);
    if (!statusText.isEmpty()) m_statusText = statusText;
    update();
}

void LoadingPage::onTick() {
    const qint64 ms = m_elapsed.elapsed();
    m_phase += 0.045;

    while (m_stageIndex + 1 < static_cast<int>(kStages.size()) &&
           ms >= kStages[m_stageIndex + 1].elapsedMs) {
        ++m_stageIndex;
        m_targetProgress = kStages[m_stageIndex].progress;
        m_statusText = QString::fromUtf8(kStages[m_stageIndex].text);
        if (m_stageIndex == 2 && !m_workbenchPrepared) {
            m_workbenchPrepared = true;
            repaint();
            QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
            emit prepareWorkbench();
        }
    }

    m_progress += (m_targetProgress - m_progress) * 0.16;
    if (std::abs(m_targetProgress - m_progress) < 0.004) m_progress = m_targetProgress;

    if (m_stageIndex == static_cast<int>(kStages.size()) - 1 && m_progress >= 0.995 && !m_launchEmitted) {
        m_progress = 1.0;
        m_launchEmitted = true;
        m_timer->stop();
        repaint();
        emit readyToLaunch();
        return;
    }

    update();
}

void LoadingPage::paintEvent(QPaintEvent*) {
    const auto& c = Theme::colors();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const QRectF card = QRectF(rect()).adjusted(14.0, 14.0, -14.0, -14.0);
    constexpr qreal kRadius = 18.0;

    // Soft outer ambient shadow
    for (int i = 3; i >= 1; --i) {
        QColor sh = c.glassShadow;
        sh.setAlpha(std::max(10, c.glassShadow.alpha() / (i + 1)));
        p.setPen(Qt::NoPen);
        p.setBrush(sh);
        p.drawRoundedRect(card.adjusted(-i * 1.5, -i * 0.5 + 2.0, i * 1.5, i * 2.5 + 2.0),
                          kRadius + i, kRadius + i);
    }

    // Clip card to ambient glass backdrop + frosted glass overlay
    p.save();
    QPainterPath cardClip;
    cardClip.addRoundedRect(card, kRadius, kRadius);
    p.setClipPath(cardClip);

    Theme::paintAmbientBackdrop(p, card.toRect());

    QLinearGradient glassFill(card.topLeft(), card.bottomRight());
    glassFill.setColorAt(0.0, c.glassPanel);
    glassFill.setColorAt(1.0, c.glassPanelBottom);
    p.fillRect(card, glassFill);

    // Animated CFD streamline ribbons sweeping across the upper backdrop
    for (int i = 0; i < 6; ++i) {
        const qreal t = i / 5.0;
        const qreal yBase = card.top() + 54.0 + i * 22.0;
        const qreal amp = 11.0 + t * 9.0;
        QPainterPath stream;
        stream.moveTo(card.left() - 10.0, yBase);
        for (int s = 1; s <= 24; ++s) {
            const qreal u = s / 24.0;
            const qreal x = card.left() - 10.0 + u * (card.width() + 20.0);
            const qreal bump = std::exp(-std::pow((u - 0.56) * 3.8, 2.0)) * (24.0 - i * 3.0);
            const qreal wave = std::sin(u * 6.28318 - m_phase + i * 0.65) * amp * 0.35;
            stream.lineTo(x, yBase - bump + wave);
        }
        QColor lineCol = (i % 2 == 0) ? c.accent : c.orbSecondary;
        lineCol.setAlpha(Theme::isDark() ? (55 + i * 10) : (48 + i * 8));
        p.setPen(QPen(lineCol, 1.8 - t * 0.4, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawPath(stream);
    }

    // Subtle specular glass diagonal sheen
    QLinearGradient sheen(card.topLeft(), QPointF(card.center().x(), card.bottom()));
    QColor sheenCol = c.glassInnerHighlight;
    sheenCol.setAlpha(Theme::isDark() ? 22 : 95);
    sheen.setColorAt(0.0, sheenCol);
    sheen.setColorAt(0.55, Qt::transparent);
    p.fillRect(card, sheen);
    p.restore();

    // Outer glass rim + top inner highlight
    p.setPen(QPen(c.glassEdgeStrong, 1.2));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(card, kRadius, kRadius);

    p.setPen(QPen(c.glassInnerHighlight, 1.0));
    p.drawLine(QPointF(card.left() + kRadius, card.top() + 1.2),
               QPointF(card.right() - kRadius, card.top() + 1.2));

    // Top badge pill
    const QRectF badgeRect(card.left() + 28.0, card.top() + 24.0, 178.0, 24.0);
    Theme::paintGlassCard(p, badgeRect, 12.0, true, c.accentSoft, c.glassEdgeStrong);
    p.setPen(c.accent);
    p.setFont(Theme::uiFont(8.5, true));
    p.drawText(badgeRect, Qt::AlignCenter, "NSTL CFD  ·  PROTOTYPE v0.1");

    // Title & subtitle
    p.setPen(c.text);
    p.setFont(Theme::uiFont(21.0, true));
    p.drawText(QRectF(card.left() + 28.0, card.top() + 64.0, card.width() - 56.0, 38.0),
               Qt::AlignLeft | Qt::AlignVCenter, "NSTL CFD");

    p.setPen(c.muted);
    p.setFont(Theme::uiFont(10.5, false));
    p.drawText(QRectF(card.left() + 28.0, card.top() + 104.0, card.width() - 56.0, 24.0),
               Qt::AlignLeft | Qt::AlignVCenter, "Unified Engineering Simulation Workbench");

    // Solver engine pills
    const std::array<const char*, 3> engines = {"OpenFOAM · FVM", "Elmer FEM · FEM", "OpenSBLI · FDM"};
    qreal pillX = card.left() + 28.0;
    const qreal pillY = card.top() + 146.0;
    p.setFont(Theme::uiFont(8.5, true));
    for (const char* eng : engines) {
        const QString label = QString::fromUtf8(eng);
        const qreal pillW = p.fontMetrics().horizontalAdvance(label) + 22.0;
        const QRectF pill(pillX, pillY, pillW, 26.0);
        Theme::paintGlassCard(p, pill, 13.0, true);
        p.setPen(c.text);
        p.drawText(pill, Qt::AlignCenter, label);
        pillX += pillW + 10.0;
    }

    // Bottom frosted status panel
    const QRectF footer(card.left() + 24.0, card.bottom() - 96.0, card.width() - 48.0, 72.0);
    Theme::paintGlassCard(p, footer, 12.0, false, c.glassField, c.glassEdgeStrong);

    p.setPen(c.text);
    p.setFont(Theme::uiFont(9.0, true));
    p.drawText(QRectF(footer.left() + 16.0, footer.top() + 12.0, footer.width() - 80.0, 20.0),
               Qt::AlignLeft | Qt::AlignVCenter, m_statusText);

    p.setPen(c.accent);
    p.setFont(Theme::monoFont(9.0));
    p.drawText(QRectF(footer.right() - 68.0, footer.top() + 12.0, 52.0, 20.0),
               Qt::AlignRight | Qt::AlignVCenter,
               QString("%1%").arg(static_cast<int>(std::lround(m_progress * 100.0))));

    // Glass progress track + glowing gradient fill
    const QRectF track(footer.left() + 16.0, footer.bottom() - 24.0, footer.width() - 32.0, 10.0);
    p.setPen(QPen(c.border, 1.0));
    p.setBrush(c.glassPanelBottom);
    p.drawRoundedRect(track, 5.0, 5.0);

    const qreal fillW = std::max(10.0, track.width() * m_progress);
    const QRectF fillRect(track.left(), track.top(), std::min(track.width(), fillW), track.height());
    QLinearGradient barGrad(fillRect.topLeft(), fillRect.topRight());
    barGrad.setColorAt(0.0, c.glassAccentStart);
    barGrad.setColorAt(1.0, c.glassAccentEnd);
    p.setPen(Qt::NoPen);
    p.setBrush(barGrad);
    p.drawRoundedRect(fillRect, 5.0, 5.0);
}

} // namespace nstl::cfd
