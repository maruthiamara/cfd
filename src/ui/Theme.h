#pragma once

#include <QColor>
#include <QFont>
#include <QString>

class QPainter;
class QRect;
class QRectF;

namespace nstl::cfd {

// Central colour tokens. Every widget, icon and chart reads from here so the
// light and dark themes always stay consistent.
struct ThemeColors {
    QColor window;      // application chrome
    QColor panel;       // docks, forms
    QColor field;       // inputs, lists, plot canvases
    QColor raised;      // buttons, headers
    QColor hover;
    QColor border;
    QColor borderStrong;
    QColor text;
    QColor muted;
    QColor accent;
    QColor accentHover;
    QColor accentSoft;  // selection background
    QColor onAccent;
    QColor ok;
    QColor warn;
    QColor error;
    QColor infoBg, infoBorder, infoText;
    QColor warnBg, warnBorder, warnText;
    QColor errorBg, errorBorder, errorText;
    QColor menuBg, menuText, menuHover; // glass title strip
    QColor sceneTop;    // 3D viewport gradient
    QColor sceneBottom;
    QColor highlight;   // selected patch in 3D

    // Glassmorphism surface & atmospheric backdrop tokens
    QColor bgStart;
    QColor bgMid;
    QColor bgEnd;
    QColor orbPrimary;
    QColor orbSecondary;
    QColor glassPanel;
    QColor glassPanelBottom;
    QColor glassField;
    QColor glassRaised;
    QColor glassHover;
    QColor glassEdge;
    QColor glassEdgeStrong;
    QColor glassInnerHighlight;
    QColor glassShadow;
    QColor glassMenuBg;
    QColor glassAccentStart;
    QColor glassAccentEnd;
};

class Theme {
public:
    static const ThemeColors& colors();
    static bool isDark();
    static void apply(bool dark);               // palette + style sheet on qApp
    static QFont monoFont(double pointSize = 8.5);
    static QFont uiFont(double pointSize = 9.0, bool bold = false);
    static void paintAmbientBackdrop(QPainter& p, const QRect& rect);
    static void paintGlassCard(QPainter& p, const QRectF& rect, qreal radius = 10.0,
                               bool elevated = false, const QColor& tint = QColor(),
                               const QColor& borderOverride = QColor());
};

} // namespace nstl::cfd
