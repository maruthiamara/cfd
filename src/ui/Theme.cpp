#include "Theme.h"
#include <QApplication>
#include <QPalette>
#include <QVector>

namespace nstl::cfd {

namespace {

bool g_dark = false;

ThemeColors lightColors() {
    ThemeColors c;
    c.window = QColor("#e7e9ed");
    c.panel = QColor("#f7f8fa");
    c.field = QColor("#ffffff");
    c.raised = QColor("#ffffff");
    c.hover = QColor("#e9edf4");
    c.border = QColor("#d0d5dd");
    c.borderStrong = QColor("#a6aebb");
    c.text = QColor("#1a2436");
    c.muted = QColor("#5b6679");
    c.accent = QColor("#1f3f75");
    c.accentHover = QColor("#2d5598");
    c.accentSoft = QColor("#d9e2f1");
    c.onAccent = QColor("#ffffff");
    c.ok = QColor("#1b7f4b");
    c.warn = QColor("#b26a00");
    c.error = QColor("#c0322b");
    c.infoBg = QColor("#e8eef8"); c.infoBorder = QColor("#bccbe4"); c.infoText = QColor("#1f3a68");
    c.warnBg = QColor("#fdf3dd"); c.warnBorder = QColor("#ecd292"); c.warnText = QColor("#6b4300");
    c.errorBg = QColor("#fcebea"); c.errorBorder = QColor("#efb9b5"); c.errorText = QColor("#8a1f19");
    c.sceneTop = QColor("#a3acb9");
    c.sceneBottom = QColor("#f1f3f6");
    c.highlight = QColor("#f2960f");
    c.field = QColor("#ffffff");
    c.raised = QColor("#ffffff");
    c.onAccent = QColor("#ffffff");
    c.menuBg = QColor("#16294a");
    c.menuText = QColor("#ffffff");
    c.menuHover = QColor("#2c4674");
    return c;
}

ThemeColors darkColors() {
    ThemeColors c;
    c.window = QColor("#10141c");
    c.panel = QColor("#181e29");
    c.field = QColor("#11161f");
    c.raised = QColor("#242c3a");
    c.hover = QColor("#2a3445");
    c.border = QColor("#2e3848");
    c.borderStrong = QColor("#4b586e");
    c.text = QColor("#e0e5ee");
    c.muted = QColor("#98a3b6");
    c.accent = QColor("#7ba3ea");
    c.accentHover = QColor("#97b8f1");
    c.accentSoft = QColor("#24375a");
    c.onAccent = QColor("#0b1730");
    c.ok = QColor("#4cc38a");
    c.warn = QColor("#e5a83b");
    c.error = QColor("#f0766e");
    c.infoBg = QColor("#1b2740"); c.infoBorder = QColor("#30456e"); c.infoText = QColor("#c3d4f2");
    c.warnBg = QColor("#352a14"); c.warnBorder = QColor("#5e4a1f"); c.warnText = QColor("#f2d597");
    c.errorBg = QColor("#3a1f1e"); c.errorBorder = QColor("#6a3431"); c.errorText = QColor("#f8c0bb");
    c.sceneTop = QColor("#0d1118");
    c.sceneBottom = QColor("#3c4655");
    c.highlight = QColor("#ffab2e");
    c.menuBg = QColor("#0c1730");
    c.menuText = QColor("#e6ecf8");
    c.menuHover = QColor("#24375a");
    return c;
}

// Tokens are written as @name; longest names are replaced first so that
// @accentSoft is not clobbered by @accent.
const char* kStyleSheet = R"QSS(
QMainWindow, QDialog { background: @window; }
QMainWindow::separator { background: @window; width: 5px; height: 5px; }
QMainWindow::separator:hover { background: @accent; }
QToolTip { background: @panel; color: @text; border: 1px solid @borderStrong; padding: 4px 6px; }

/* ---- menu, toolbar, status bar ---- */
QMenuBar { background: @menuBg; color: @menuText; padding: 1px 4px; border: none; }
QMenuBar::item { padding: 5px 10px; background: transparent; color: @menuText; border-radius: 3px; }
QMenuBar::item:selected { background: @menuHover; }
QMenu { background: @panel; color: @text; border: 1px solid @borderStrong; padding: 4px; }
QMenu::item { padding: 5px 28px 5px 10px; border-radius: 3px; }
QMenu::item:selected { background: @accentSoft; color: @text; }
QMenu::item:disabled { color: @borderStrong; }
QMenu::separator { height: 1px; background: @border; margin: 4px 6px; }
QMenu::icon { padding-left: 6px; }
QToolBar { background: @panel; border: none; border-bottom: 1px solid @border; padding: 3px 6px; spacing: 2px; }
QToolBar::separator { background: @border; width: 1px; margin: 5px 5px; }
QToolButton { background: transparent; color: @text; border: 1px solid transparent; border-radius: 4px; padding: 4px 6px; }
QToolButton:hover { background: @hover; }
QToolButton:pressed, QToolButton:checked { background: @accentSoft; border-color: @accent; }
QToolButton:disabled { color: @borderStrong; }
QToolButton#runButton { background: @accent; color: @onAccent; font-weight: 600; padding: 5px 12px; }
QToolButton#runButton:hover { background: @accentHover; }
QToolButton#runButton:disabled { background: @raised; color: @borderStrong; border-color: @border; }
QStatusBar { background: @panel; color: @muted; border-top: 1px solid @border; }
QStatusBar::item { border: none; }
QStatusBar QLabel { color: @muted; padding: 0 6px; }

/* ---- docks ---- */
QDockWidget { color: @text; font-weight: 600; }
QDockWidget::title { background: @panel; border-bottom: 1px solid @border; padding: 6px 8px; text-align: left; }
#simulationPanel, #propertiesPanel, #outputPanel, #centerViewportHost, #scrollAreaContents, #moduleStack,
#sceneHeader { background: @panel; }
QScrollArea { background: @panel; border: none; }

/* ---- tabs ---- */
QTabWidget::pane { border: none; border-top: 1px solid @border; background: @panel; }
QTabBar { background: transparent; }
QTabBar::tab { background: transparent; color: @muted; padding: 6px 12px; border: none; border-bottom: 2px solid transparent; }
QTabBar::tab:hover { color: @text; background: @hover; }
QTabBar::tab:selected { color: @text; border-bottom: 2px solid @accent; font-weight: 600; }

/* ---- inputs ---- */
QLineEdit, QPlainTextEdit, QComboBox, QAbstractSpinBox {
  background: @field; color: @text; border: 1px solid @border; border-radius: 3px;
  selection-background-color: @accent; selection-color: @onAccent; }
QLineEdit, QComboBox, QAbstractSpinBox { padding: 2px 6px; min-height: 20px; }
QLineEdit:hover, QComboBox:hover, QAbstractSpinBox:hover { border-color: @borderStrong; }
QLineEdit:focus, QPlainTextEdit:focus, QComboBox:focus, QAbstractSpinBox:focus { border-color: @accent; }
QLineEdit:read-only { background: @panel; color: @muted; }
QLineEdit:disabled, QComboBox:disabled, QAbstractSpinBox:disabled { background: @panel; color: @borderStrong; }
QComboBox::drop-down { border: none; width: 20px; }
QComboBox::down-arrow { image: url(:/ui/down_@mode.png); width: 10px; height: 10px; }
QComboBox QAbstractItemView { background: @field; color: @text; border: 1px solid @borderStrong;
  selection-background-color: @accentSoft; selection-color: @text; outline: none; }
QComboBox QAbstractItemView::item { min-height: 24px; padding: 0 6px; }
QComboBox QAbstractItemView::item:selected { background: @accentSoft; color: @text; }
QComboBox QAbstractItemView::item:disabled { color: @borderStrong; }
QAbstractSpinBox::up-button { subcontrol-origin: border; subcontrol-position: top right; width: 17px; border: none; }
QAbstractSpinBox::down-button { subcontrol-origin: border; subcontrol-position: bottom right; width: 17px; border: none; }
QAbstractSpinBox::up-button:hover, QAbstractSpinBox::down-button:hover { background: @hover; }
QAbstractSpinBox::up-arrow { image: url(:/ui/up_@mode.png); width: 8px; height: 8px; }
QAbstractSpinBox::down-arrow { image: url(:/ui/down_@mode.png); width: 8px; height: 8px; }
QCheckBox { color: @text; spacing: 7px; }
QCheckBox:disabled { color: @borderStrong; }
QCheckBox::indicator, QTreeView::indicator { width: 13px; height: 13px; border: 1px solid @borderStrong; border-radius: 3px; background: @field; }
QCheckBox::indicator:hover, QTreeView::indicator:hover { border-color: @accent; }
QCheckBox::indicator:checked, QTreeView::indicator:checked { background: @accent; border-color: @accent; image: url(:/ui/check_@mode.png); }

QPlainTextEdit#consoleOutput { font-family: "Cascadia Mono", "Consolas", "JetBrains Mono", "DejaVu Sans Mono", monospace; }

/* ---- buttons ---- */
QPushButton { background: @raised; color: @text; border: 1px solid @border; border-radius: 4px; padding: 4px 10px; min-height: 18px; }
QPushButton:hover { background: @hover; border-color: @borderStrong; }
QPushButton:pressed { background: @accentSoft; }
QPushButton:focus { border-color: @accent; }
QPushButton:checked { background: @accentSoft; border-color: @accent; }
QPushButton:disabled { color: @borderStrong; background: @panel; }
QPushButton[role="primary"], QPushButton:default { background: @accent; color: @onAccent; border-color: @accent; font-weight: 600; }
QPushButton[role="primary"]:hover, QPushButton:default:hover { background: @accentHover; border-color: @accentHover; }
QPushButton[role="primary"]:disabled { background: @panel; color: @borderStrong; border-color: @border; }
QToolButton[role="card"] { background: @field; border: 1px solid @border; border-radius: 6px; padding: 10px 6px; }
QToolButton[role="card"]:hover { border-color: @borderStrong; background: @hover; }
QToolButton[role="card"]:checked { border: 2px solid @accent; background: @accentSoft; }
QToolButton[role="section"] { background: @window; border: none; border-radius: 0; font-weight: 600; padding: 5px 6px; text-align: left; }
QToolButton[role="section"]:hover { background: @hover; }

QDialogButtonBox { dialogbuttonbox-buttons-have-icons: 0; }

/* ---- lists, tables, tree ---- */
QAbstractItemView { background: @field; color: @text; alternate-background-color: @panel; border: 1px solid @border; border-radius: 3px;
  selection-background-color: @accentSoft; selection-color: @text; outline: none; }
QListWidget::item { padding: 3px 4px; }
QListWidget::item:hover, QTableWidget::item:hover { background: @hover; }
QListWidget::item:selected, QTableWidget::item:selected { background: @accentSoft; color: @text; }
QTreeView#workflowTree { border: none; border-top: 1px solid @border; border-radius: 0; }
QTreeView::item { min-height: 23px; border: none; }
QTreeView::item:hover { background: @hover; }
QTreeView::item:selected { background: @accentSoft; color: @text; }
QTreeView::branch { background: transparent; }
QTreeView::branch:has-children:closed { image: url(:/ui/right_@mode.png); }
QTreeView::branch:has-children:open { image: url(:/ui/down_@mode.png); }
QTableWidget { gridline-color: @border; }
QHeaderView { background: @panel; }
QHeaderView::section { background: @panel; color: @muted; border: none; border-bottom: 1px solid @border; border-right: 1px solid @border; padding: 4px 6px; }
QTableCornerButton::section { background: @panel; border: none; }

/* ---- progress ---- */
QProgressBar { background: @field; border: 1px solid @border; border-radius: 3px; color: @text; text-align: center; }
QProgressBar::chunk { background: @accent; border-radius: 2px; }
QProgressBar[state="failed"]::chunk { background: @error; }
QProgressBar#readinessBar { max-height: 5px; min-height: 5px; border: none; background: @border; border-radius: 2px; }
QProgressBar#readinessBar[state="ready"]::chunk { background: @ok; }
QProgressBar#readinessBar[state="blocked"]::chunk { background: @warn; }

/* ---- scroll bars ---- */
QScrollBar:vertical { background: transparent; width: 11px; margin: 0; }
QScrollBar:horizontal { background: transparent; height: 11px; margin: 0; }
QScrollBar::handle { background: @border; border-radius: 3px; margin: 2px; }
QScrollBar::handle:vertical { min-height: 28px; }
QScrollBar::handle:horizontal { min-width: 28px; }
QScrollBar::handle:hover { background: @borderStrong; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

/* ---- text roles ---- */
QLabel { color: @text; }
QLabel:disabled { color: @borderStrong; }
QLabel[role="title"] { font-size: 13pt; font-weight: 600; }
QLabel[role="heading"] { font-weight: 600; }
QLabel[role="muted"] { color: @muted; }
QLabel[role="info"] { background: @infoBg; color: @infoText; border: 1px solid @infoBorder; border-radius: 4px; padding: 6px 8px; }
QLabel[role="warn"] { background: @warnBg; color: @warnText; border: 1px solid @warnBorder; border-radius: 4px; padding: 6px 8px; }
QLabel[role="error"] { background: @errorBg; color: @errorText; border: 1px solid @errorBorder; border-radius: 4px; padding: 6px 8px; }
QLabel[role="drop"] { color: @muted; border: 1px dashed @borderStrong; border-radius: 4px; padding: 12px; }
QLabel[role="drop"][active="true"] { color: @text; border-color: @accent; background: @accentSoft; }
QLabel[chip="ok"], QLabel[chip="warn"], QLabel[chip="error"], QLabel[chip="busy"], QLabel[chip="idle"] {
  border-radius: 8px; padding: 0 8px; min-height: 17px; max-height: 17px; font-weight: 600; }
QLabel[chip="ok"] { color: @ok; border: 1px solid @ok; }
QLabel[chip="warn"] { color: @warn; border: 1px solid @warn; }
QLabel[chip="error"] { color: @error; border: 1px solid @error; }
QLabel[chip="busy"] { color: @onAccent; background: @accent; border: 1px solid @accent; }
QLabel[chip="idle"] { color: @muted; border: 1px solid @borderStrong; }
)QSS";

QString buildStyleSheet(const ThemeColors& c) {
    const QVector<QPair<const char*, QColor>> tokens = {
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
    for (const auto& t : tokens) s.replace(QLatin1String(t.first), t.second.name());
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

} // namespace nstl::cfd
