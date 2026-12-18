#pragma once

#include <QColor>
#include <QFont>
#include <QString>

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
    QColor menuBg, menuText, menuHover; // navy title strip
    QColor sceneTop;    // 3D viewport gradient
    QColor sceneBottom;
    QColor highlight;   // selected patch in 3D
};

class Theme {
public:
    static const ThemeColors& colors();
    static bool isDark();
    static void apply(bool dark);               // palette + style sheet on qApp
    static QFont monoFont(double pointSize = 8.5);
    static QFont uiFont(double pointSize = 9.0, bool bold = false);
};

} // namespace nstl::cfd
