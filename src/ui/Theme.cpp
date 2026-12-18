#include "Theme.h"
#include <QApplication>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QRadialGradient>
#include <QVector>

namespace nstl::cfd {

namespace {

bool g_dark = false;

ThemeColors lightColors() {
    ThemeColors c;
    c.window = QColor("#dbe4f0");
    c.panel = QColor("#eef3fa");
    c.field = QColor("#f9fbff");
    c.raised = QColor("#f5f8fd");
    c.hover = QColor(255, 255, 255, 195);
    c.border = QColor(148, 168, 196, 115);
    c.borderStrong = QColor(112, 134, 166, 175);
    c.text = QColor("#122033");
    c.muted = QColor("#4d607a");
    c.accent = QColor("#1e56a0");
    c.accentHover = QColor("#2c6ec4");
    c.accentSoft = QColor(30, 86, 160, 42);
    c.onAccent = QColor("#ffffff");
    c.ok = QColor("#127c4d");
    c.warn = QColor("#a86200");
    c.error = QColor("#c2322b");
    c.infoBg = QColor(222, 236, 254, 190); c.infoBorder = QColor(126, 166, 224, 180); c.infoText = QColor("#173a6b");
    c.warnBg = QColor(254, 241, 206, 195); c.warnBorder = QColor(228, 186, 94, 190);  c.warnText = QColor("#663f00");
    c.errorBg = QColor(253, 226, 224, 195); c.errorBorder = QColor(230, 146, 140, 190); c.errorText = QColor("#871d18");
    c.sceneTop = QColor("#b7c7dc");
    c.sceneBottom = QColor("#eef3fa");
    c.highlight = QColor("#f08c00");
    c.menuBg = QColor("#183056");
    c.menuText = QColor("#f5f8ff");
    c.menuHover = QColor(255, 255, 255, 42);

    c.bgStart = QColor("#cfe0f5");
    c.bgMid = QColor("#e3ebf7");
    c.bgEnd = QColor("#d5def0");
    c.orbPrimary = QColor(88, 152, 245, 95);
    c.orbSecondary = QColor(102, 204, 214, 80);
    c.glassPanel = QColor(255, 255, 255, 178);
    c.glassPanelBottom = QColor(238, 245, 255, 148);
    c.glassField = QColor(255, 255, 255, 192);
    c.glassRaised = QColor(255, 255, 255, 208);
    c.glassHover = QColor(255, 255, 255, 232);
    c.glassEdge = QColor(255, 255, 255, 195);
    c.glassEdgeStrong = QColor(168, 192, 224, 185);
    c.glassInnerHighlight = QColor(255, 255, 255, 225);
    c.glassShadow = QColor(24, 48, 86, 36);
    c.glassMenuBg = QColor(22, 44, 82, 225);
    c.glassAccentStart = QColor("#296bc2");
    c.glassAccentEnd = QColor("#174789");
    return c;
}

ThemeColors darkColors() {
    ThemeColors c;
    c.window = QColor("#0b111c");
    c.panel = QColor("#141e2e");
    c.field = QColor("#0e1624");
    c.raised = QColor("#1e2b3f");
    c.hover = QColor(255, 255, 255, 28);
    c.border = QColor(156, 186, 230, 52);
    c.borderStrong = QColor(166, 196, 240, 102);
    c.text = QColor("#e8effa");
    c.muted = QColor("#9cb0cc");
    c.accent = QColor("#6ca6ff");
    c.accentHover = QColor("#8ab9ff");
    c.accentSoft = QColor(108, 166, 255, 52);
    c.onAccent = QColor("#09162b");
    c.ok = QColor("#4dd496");
    c.warn = QColor("#f0b446");
    c.error = QColor("#f57b72");
    c.infoBg = QColor(34, 62, 108, 160);  c.infoBorder = QColor(96, 146, 224, 120); c.infoText = QColor("#cde0ff");
    c.warnBg = QColor(78, 56, 20, 165);   c.warnBorder = QColor(186, 138, 50, 125);  c.warnText = QColor("#fae0a2");
    c.errorBg = QColor(88, 34, 34, 165);  c.errorBorder = QColor(196, 86, 82, 125);  c.errorText = QColor("#ffc7c2");
    c.sceneTop = QColor("#09101b");
    c.sceneBottom = QColor("#25364d");
    c.highlight = QColor("#ffad33");
    c.menuBg = QColor("#0b1526");
    c.menuText = QColor("#edf3ff");
    c.menuHover = QColor(138, 185, 255, 45);

    c.bgStart = QColor("#09101d");
    c.bgMid = QColor("#0f1b2e");
    c.bgEnd = QColor("#0b1726");
    c.orbPrimary = QColor(56, 124, 240, 82);
    c.orbSecondary = QColor(32, 184, 198, 62);
    c.glassPanel = QColor(24, 36, 56, 178);
    c.glassPanelBottom = QColor(16, 25, 40, 162);
    c.glassField = QColor(14, 22, 36, 175);
    c.glassRaised = QColor(36, 52, 78, 182);
    c.glassHover = QColor(54, 76, 112, 196);
    c.glassEdge = QColor(255, 255, 255, 38);
    c.glassEdgeStrong = QColor(172, 204, 255, 84);
    c.glassInnerHighlight = QColor(255, 255, 255, 58);
    c.glassShadow = QColor(0, 4, 14, 115);
    c.glassMenuBg = QColor(12, 22, 40, 220);
    c.glassAccentStart = QColor("#7ab0ff");
    c.glassAccentEnd = QColor("#4d88e8");
    return c;
}

QString toCssColor(const QColor& col) {
    if (col.alpha() == 255) return col.name();
    return QString("rgba(%1, %2, %3, %4)")
        .arg(col.red()).arg(col.green()).arg(col.blue()).arg(col.alpha());
}

// Tokens are written as @name; longest names are replaced first so that
// @accentSoft is not clobbered by @accent.
const char* kStyleSheet = R"QSS(
QMainWindow {
  background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 @bgStart, stop:0.5 @bgMid, stop:1 @bgEnd);
}
QDialog {
  background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 @bgStart, stop:0.5 @bgMid, stop:1 @bgEnd);
}
QMainWindow::separator { background: transparent; width: 6px; height: 6px; }
QMainWindow::separator:hover { background: @accentSoft; border-radius: 3px; }
QToolTip {
  background: @panel; color: @text; border: 1px solid @glassEdgeStrong;
  border-radius: 7px; padding: 5px 8px;
}

/* ---- menu, toolbar, status bar ---- */
QMenuBar {
  background: @glassMenuBg; color: @menuText; padding: 2px 6px;
  border: none; border-bottom: 1px solid @glassEdge;
}
QMenuBar::item { padding: 5px 11px; background: transparent; color: @menuText; border-radius: 6px; margin: 1px 1px; }
QMenuBar::item:selected { background: @menuHover; }
QMenu {
  background: @panel; color: @text; border: 1px solid @glassEdgeStrong;
  border-radius: 8px; padding: 5px;
}
QMenu::item { padding: 6px 28px 6px 12px; border-radius: 5px; }
QMenu::item:selected { background: @accentSoft; color: @text; }
QMenu::item:disabled { color: @borderStrong; }
QMenu::separator { height: 1px; background: @border; margin: 4px 8px; }
QMenu::icon { padding-left: 6px; }

QToolBar {
  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 @glassRaised, stop:1 @glassPanel);
  border: none; border-bottom: 1px solid @glassEdge; padding: 4px 8px; spacing: 3px;
}
QToolBar::separator { background: @border; width: 1px; margin: 5px 6px; }
QToolButton {
  background: transparent; color: @text; border: 1px solid transparent;
  border-radius: 7px; padding: 4px 7px;
}
QToolButton:hover { background: @glassHover; border-color: @glassEdge; }
QToolButton:pressed, QToolButton:checked { background: @accentSoft; border-color: @accent; }
QToolButton:disabled { color: @borderStrong; }
QToolButton#runButton {
  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 @glassAccentStart, stop:1 @glassAccentEnd);
  color: @onAccent; border: 1px solid @glassEdge; border-radius: 7px;
  font-weight: 600; padding: 5px 14px;
}
QToolButton#runButton:hover { background: @accentHover; }
QToolButton#runButton:disabled { background: @glassRaised; color: @borderStrong; border-color: @border; }

QStatusBar {
  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 @glassPanel, stop:1 @glassPanelBottom);
  color: @muted; border-top: 1px solid @glassEdge; padding: 2px 6px;
}
QStatusBar::item { border: none; }
QStatusBar QLabel { color: @muted; padding: 0 6px; }

/* ---- glass docks & panels ---- */
QDockWidget { color: @text; font-weight: 600; background: transparent; }
QDockWidget::title {
  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 @glassRaised, stop:1 @glassPanel);
  border: 1px solid @glassEdge; border-bottom: 1px solid @border;
  border-top-left-radius: 10px; border-top-right-radius: 10px;
  padding: 6px 10px; text-align: left;
}
#simulationPanel, #propertiesPanel, #outputPanel {
  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 @glassPanel, stop:1 @glassPanelBottom);
  border: 1px solid @glassEdge; border-top: none;
  border-bottom-left-radius: 10px; border-bottom-right-radius: 10px;
}
#centerViewportHost {
  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 @glassPanel, stop:1 @glassPanelBottom);
  border: 1px solid @glassEdge; border-radius: 10px;
}
#sceneHeader {
  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 @glassRaised, stop:1 @glassPanel);
  border-bottom: 1px solid @border;
  border-top-left-radius: 10px; border-top-right-radius: 10px;
}
QToolBar#viewToolbar { background: transparent; border: none; padding: 2px; spacing: 2px; }
#scrollAreaContents, #moduleStack, QStackedWidget > QWidget { background: transparent; }
QScrollArea { background: transparent; border: none; }

/* ---- tabs ---- */
QTabWidget::pane {
  border: none; border-top: 1px solid @border; background: transparent;
}
QTabBar { background: transparent; }
QTabBar::tab {
  background: transparent; color: @muted; padding: 6px 13px; margin: 3px 2px;
  border: 1px solid transparent; border-radius: 7px;
}
QTabBar::tab:hover { color: @text; background: @glassHover; border-color: @glassEdge; }
QTabBar::tab:selected {
  color: @text; background: @glassRaised; border: 1px solid @glassEdgeStrong;
  border-bottom: 2px solid @accent; font-weight: 600;
}

/* ---- inputs ---- */
QLineEdit, QPlainTextEdit, QComboBox, QAbstractSpinBox {
  background: @glassField; color: @text; border: 1px solid @border; border-radius: 7px;
  selection-background-color: @accent; selection-color: @onAccent;
}
QLineEdit, QComboBox, QAbstractSpinBox { padding: 3px 8px; min-height: 21px; }
QLineEdit:hover, QPlainTextEdit:hover, QComboBox:hover, QAbstractSpinBox:hover {
  border-color: @borderStrong; background: @glassRaised;
}
QLineEdit:focus, QPlainTextEdit:focus, QComboBox:focus, QAbstractSpinBox:focus {
  border: 1px solid @accent; background: @glassRaised;
}
QLineEdit:read-only { background: @glassPanelBottom; color: @muted; }
QLineEdit:disabled, QComboBox:disabled, QAbstractSpinBox:disabled { background: @glassPanelBottom; color: @borderStrong; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox::down-arrow { image: url(:/ui/down_@mode.png); width: 10px; height: 10px; }
QComboBox QAbstractItemView {
  background: @field; color: @text; border: 1px solid @glassEdgeStrong; border-radius: 8px;
  padding: 3px; selection-background-color: @accentSoft; selection-color: @text; outline: none;
}
QComboBox QAbstractItemView::item { min-height: 24px; padding: 2px 8px; border-radius: 5px; }
QComboBox QAbstractItemView::item:selected { background: @accentSoft; color: @text; }
QComboBox QAbstractItemView::item:disabled { color: @borderStrong; }
QAbstractSpinBox::up-button { subcontrol-origin: border; subcontrol-position: top right; width: 18px; border: none; border-top-right-radius: 6px; }
QAbstractSpinBox::down-button { subcontrol-origin: border; subcontrol-position: bottom right; width: 18px; border: none; border-bottom-right-radius: 6px; }
QAbstractSpinBox::up-button:hover, QAbstractSpinBox::down-button:hover { background: @glassHover; }
QAbstractSpinBox::up-arrow { image: url(:/ui/up_@mode.png); width: 8px; height: 8px; }
QAbstractSpinBox::down-arrow { image: url(:/ui/down_@mode.png); width: 8px; height: 8px; }
QCheckBox { color: @text; spacing: 8px; }
QCheckBox:disabled { color: @borderStrong; }
QCheckBox::indicator, QTreeView::indicator {
  width: 14px; height: 14px; border: 1px solid @borderStrong; border-radius: 4px; background: @glassField;
}
QCheckBox::indicator:hover, QTreeView::indicator:hover { border-color: @accent; }
QCheckBox::indicator:checked, QTreeView::indicator:checked {
  background: @accent; border-color: @accent; image: url(:/ui/check_@mode.png);
}

QPlainTextEdit#consoleOutput {
  font-family: "Cascadia Mono", "Consolas", "JetBrains Mono", "DejaVu Sans Mono", monospace;
  background: @glassField; border: 1px solid @glassEdge; border-radius: 8px; padding: 4px;
}

/* ---- buttons & glass cards ---- */
QPushButton {
  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 @glassRaised, stop:1 @glassPanel);
  color: @text; border: 1px solid @glassEdgeStrong; border-radius: 7px; padding: 5px 12px; min-height: 19px;
}
QPushButton:hover { background: @glassHover; border-color: @accent; }
QPushButton:pressed { background: @accentSoft; }
QPushButton:focus { border-color: @accent; }
QPushButton:checked { background: @accentSoft; border-color: @accent; }
QPushButton:disabled { color: @borderStrong; background: @glassPanelBottom; border-color: @border; }
QPushButton[role="primary"], QPushButton:default {
  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 @glassAccentStart, stop:1 @glassAccentEnd);
  color: @onAccent; border: 1px solid @glassEdge; font-weight: 600;
}
QPushButton[role="primary"]:hover, QPushButton:default:hover {
  background: @accentHover; border-color: @glassInnerHighlight;
}
QPushButton[role="primary"]:disabled { background: @glassPanelBottom; color: @borderStrong; border-color: @border; }

QToolButton[role="card"] {
  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 @glassRaised, stop:1 @glassPanel);
  border: 1px solid @glassEdgeStrong; border-radius: 10px; padding: 12px 8px;
}
QToolButton[role="card"]:hover { border-color: @accent; background: @glassHover; }
QToolButton[role="card"]:checked { border: 2px solid @accent; background: @accentSoft; }

QToolButton[role="section"] {
  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 @glassRaised, stop:1 @glassPanelBottom);
  border: 1px solid @glassEdge; border-radius: 7px; font-weight: 600; padding: 6px 10px; text-align: left;
}
QToolButton[role="section"]:hover { background: @glassHover; border-color: @glassEdgeStrong; }

QDialogButtonBox { dialogbuttonbox-buttons-have-icons: 0; }

/* ---- lists, tables, tree ---- */
QAbstractItemView {
  background: @glassField; color: @text; alternate-background-color: @glassPanelBottom;
  border: 1px solid @glassEdge; border-radius: 8px;
  selection-background-color: @accentSoft; selection-color: @text; outline: none;
}
QListWidget::item { padding: 4px 6px; border-radius: 5px; }
QListWidget::item:hover, QTableWidget::item:hover { background: @glassHover; }
QListWidget::item:selected, QTableWidget::item:selected { background: @accentSoft; color: @text; }
QTreeView#workflowTree {
  background: transparent; border: none; border-top: 1px solid @border; border-radius: 0; padding: 4px;
}
QTreeView::item { min-height: 25px; border: none; border-radius: 6px; }
QTreeView::item:hover { background: @glassHover; }
QTreeView::item:selected { background: @accentSoft; color: @text; }
QTreeView::branch { background: transparent; }
QTreeView::branch:has-children:closed { image: url(:/ui/right_@mode.png); }
QTreeView::branch:has-children:open { image: url(:/ui/down_@mode.png); }
QTableWidget { gridline-color: @border; }
QHeaderView { background: transparent; }
QHeaderView::section {
  background: @glassRaised; color: @muted; border: none;
  border-bottom: 1px solid @border; border-right: 1px solid @border; padding: 5px 8px;
}
QTableCornerButton::section { background: @glassRaised; border: none; }

/* ---- progress ---- */
QProgressBar {
  background: @glassField; border: 1px solid @glassEdgeStrong; border-radius: 6px;
  color: @text; text-align: center;
}
QProgressBar::chunk {
  background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 @glassAccentStart, stop:1 @glassAccentEnd);
  border-radius: 5px;
}
QProgressBar[state="failed"]::chunk { background: @error; }
QProgressBar#readinessBar { max-height: 6px; min-height: 6px; border: none; background: @border; border-radius: 3px; }
QProgressBar#readinessBar[state="ready"]::chunk { background: @ok; border-radius: 3px; }
QProgressBar#readinessBar[state="blocked"]::chunk { background: @warn; border-radius: 3px; }

/* ---- scroll bars ---- */
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle { background: @borderStrong; border-radius: 4px; margin: 2px; }
QScrollBar::handle:vertical { min-height: 28px; }
QScrollBar::handle:horizontal { min-width: 28px; }
QScrollBar::handle:hover { background: @accent; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

/* ---- text roles ---- */
QLabel { color: @text; background: transparent; }
QLabel:disabled { color: @borderStrong; }
QLabel[role="title"] { font-size: 13pt; font-weight: 600; }
QLabel[role="heading"] { font-weight: 600; }
QLabel[role="muted"] { color: @muted; }
QLabel[role="info"] { background: @infoBg; color: @infoText; border: 1px solid @infoBorder; border-radius: 8px; padding: 7px 10px; }
QLabel[role="warn"] { background: @warnBg; color: @warnText; border: 1px solid @warnBorder; border-radius: 8px; padding: 7px 10px; }
QLabel[role="error"] { background: @errorBg; color: @errorText; border: 1px solid @errorBorder; border-radius: 8px; padding: 7px 10px; }
QLabel[role="drop"] { color: @muted; background: @glassField; border: 1px dashed @borderStrong; border-radius: 8px; padding: 14px; }
QLabel[role="drop"][active="true"] { color: @text; border-color: @accent; background: @accentSoft; }
QLabel[chip="ok"], QLabel[chip="warn"], QLabel[chip="error"], QLabel[chip="busy"], QLabel[chip="idle"] {
  border-radius: 9px; padding: 1px 9px; min-height: 18px; max-height: 18px; font-weight: 600;
}
QLabel[chip="ok"] { color: @ok; background: @glassField; border: 1px solid @ok; }
QLabel[chip="warn"] { color: @warn; background: @warnBg; border: 1px solid @warn; }
QLabel[chip="error"] { color: @error; background: @errorBg; border: 1px solid @error; }
QLabel[chip="busy"] { color: @onAccent; background: @accent; border: 1px solid @glassEdge; }
QLabel[chip="idle"] { color: @muted; background: @glassField; border: 1px solid @borderStrong; }
)QSS";

QString buildStyleSheet(const ThemeColors& c) {
    const QVector<QPair<const char*, QColor>> tokens = {
        {"@glassInnerHighlight", c.glassInnerHighlight},
        {"@glassPanelBottom", c.glassPanelBottom},
        {"@glassAccentStart", c.glassAccentStart},
        {"@glassEdgeStrong", c.glassEdgeStrong},
        {"@glassAccentEnd", c.glassAccentEnd},
        {"@glassRaised", c.glassRaised},
        {"@glassMenuBg", c.glassMenuBg},
        {"@glassShadow", c.glassShadow},
        {"@glassPanel", c.glassPanel},
        {"@glassField", c.glassField},
        {"@glassHover", c.glassHover},
        {"@glassEdge", c.glassEdge},
        {"@orbSecondary", c.orbSecondary},
        {"@orbPrimary", c.orbPrimary},
        {"@bgStart", c.bgStart},
        {"@bgMid", c.bgMid},
        {"@bgEnd", c.bgEnd},
        {"@menuHover", c.menuHover}, {"@menuText", c.menuText}, {"@menuBg", c.menuBg},
        {"@borderStrong", c.borderStrong}, {"@accentHover", c.accentHover}, {"@accentSoft", c.accentSoft},
        {"@errorBorder", c.errorBorder}, {"@infoBorder", c.infoBorder}, {"@warnBorder", c.warnBorder},
        {"@errorText", c.errorText}, {"@infoText", c.infoText}, {"@warnText", c.warnText},
        {"@errorBg", c.errorBg}, {"@infoBg", c.infoBg}, {"@warnBg", c.warnBg},
        {"@onAccent", c.onAccent}, {"@window", c.window}, {"@raised", c.raised}, {"@border", c.border},
        {"@accent", c.accent}, {"@panel", c.panel}, {"@field", c.field}, {"@hover", c.hover},
        {"@muted", c.muted}, {"@error", c.error}, {"@text", c.text}, {"@warn", c.warn}, {"@ok", c.ok},
    };
    QString s = QString::fromUtf8(kStyleSheet);
    for (const auto& t : tokens) s.replace(QLatin1String(t.first), toCssColor(t.second));
    s.replace("@mode", g_dark ? "dark" : "light");
    return s;
}

} // namespace

const ThemeColors& Theme::colors() {
    static const ThemeColors light = lightColors();
    static const ThemeColors dark = darkColors();
    return g_dark ? dark : light;
}

bool Theme::isDark() { return g_dark; }

void Theme::apply(bool dark) {
    g_dark = dark;
    const auto& c = colors();
    QPalette pal;
    pal.setColor(QPalette::Window, c.window);
    pal.setColor(QPalette::WindowText, c.text);
    pal.setColor(QPalette::Base, c.field);
    pal.setColor(QPalette::AlternateBase, c.panel);
    pal.setColor(QPalette::Text, c.text);
    pal.setColor(QPalette::Button, c.raised);
    pal.setColor(QPalette::ButtonText, c.text);
    pal.setColor(QPalette::ToolTipBase, c.panel);
    pal.setColor(QPalette::ToolTipText, c.text);
    pal.setColor(QPalette::PlaceholderText, c.muted);
    pal.setColor(QPalette::Highlight, c.accent);
    pal.setColor(QPalette::HighlightedText, c.onAccent);
    pal.setColor(QPalette::Link, c.accent);
    for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
        pal.setColor(QPalette::Disabled, role, c.borderStrong);
    }
    qApp->setPalette(pal);
    qApp->setStyleSheet(buildStyleSheet(c));
}

QFont Theme::monoFont(double pointSize) {
    QFont f;
    f.setFamilies({"Cascadia Mono", "Consolas", "JetBrains Mono", "DejaVu Sans Mono"});
    f.setStyleHint(QFont::Monospace);
    f.setPointSizeF(pointSize);
    return f;
}

QFont Theme::uiFont(double pointSize, bool bold) {
    QFont f = QApplication::font();
    f.setPointSizeF(pointSize);
    f.setBold(bold);
    return f;
}

void Theme::paintAmbientBackdrop(QPainter& p, const QRect& rect) {
    const auto& c = colors();
    p.save();
    p.setRenderHint(QPainter::Antialiasing);

    QLinearGradient base(rect.topLeft(), rect.bottomRight());
    base.setColorAt(0.0, c.bgStart);
    base.setColorAt(0.5, c.bgMid);
    base.setColorAt(1.0, c.bgEnd);
    p.fillRect(rect, base);

    const qreal w = std::max(1, rect.width());
    const qreal h = std::max(1, rect.height());

    QRadialGradient orb1(QPointF(w * 0.16, h * 0.18), std::max(w, h) * 0.48);
    orb1.setColorAt(0.0, c.orbPrimary);
    orb1.setColorAt(1.0, Qt::transparent);
    p.fillRect(rect, orb1);

    QRadialGradient orb2(QPointF(w * 0.85, h * 0.78), std::max(w, h) * 0.52);
    orb2.setColorAt(0.0, c.orbSecondary);
    orb2.setColorAt(1.0, Qt::transparent);
    p.fillRect(rect, orb2);

    p.restore();
}

void Theme::paintGlassCard(QPainter& p, const QRectF& rect, qreal radius, bool elevated,
                           const QColor& tint, const QColor& borderOverride) {
    const auto& c = colors();
    p.save();
    p.setRenderHint(QPainter::Antialiasing);

    const QRectF shadowRect = rect.translated(0.0, 2.0);
    p.setPen(Qt::NoPen);
    p.setBrush(c.glassShadow);
    p.drawRoundedRect(shadowRect, radius, radius);

    QColor top = tint.isValid() ? tint : (elevated ? c.glassRaised : c.glassPanel);
    QColor bottom = tint.isValid() ? tint.darker(104) : c.glassPanelBottom;
    if (tint.isValid()) bottom.setAlpha(std::max(120, tint.alpha() - 24));

    QLinearGradient fill(rect.topLeft(), rect.bottomLeft());
    fill.setColorAt(0.0, top);
    fill.setColorAt(1.0, bottom);

    const QColor borderCol = borderOverride.isValid() ? borderOverride : c.glassEdgeStrong;
    p.setPen(QPen(borderCol, 1.0));
    p.setBrush(fill);
    p.drawRoundedRect(rect, radius, radius);

    // Subtle specular top rim inside the glass edge
    if (rect.width() > radius * 2.0 + 4.0) {
        p.setPen(QPen(c.glassInnerHighlight, 1.0));
        p.drawLine(QPointF(rect.left() + radius, rect.top() + 1.0),
                   QPointF(rect.right() - radius, rect.top() + 1.0));
    }

    p.restore();
}

} // namespace nstl::cfd
