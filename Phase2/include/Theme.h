#pragma once
#include <QString>
#include <QColor>
#include <QFont>

// ─── NexusDM Design Tokens ────────────────────────────────────────────────────
// Matches the HTML/CSS mockup exactly

namespace Theme {

// Backgrounds
constexpr auto BG0  = "#08080b";   // deepest — titlebar, sidebar, statusbar
constexpr auto BG1  = "#0e0e12";   // toolbar, column header, bottom panel
constexpr auto BG2  = "#141418";   // search input, hover surface
constexpr auto BG3  = "#1c1c22";   // active hover, btn hover

// Borders
constexpr auto B1   = "rgba(255,255,255,0.06)";
constexpr auto B2   = "rgba(255,255,255,0.11)";
constexpr auto B3   = "rgba(255,255,255,0.18)";

// Text
constexpr auto T1   = "#f0f0f5";                    // primary
constexpr auto T2   = "rgba(255,255,255,0.48)";     // secondary
constexpr auto T3   = "rgba(255,255,255,0.20)";     // tertiary/muted

// Accent colors
constexpr auto BLUE   = "#0A84FF";
constexpr auto GREEN  = "#32d74b";
constexpr auto AMBER  = "#ff9f0a";
constexpr auto RED    = "#ff453a";
constexpr auto PURPLE = "#bf5af2";

// Semantic QColors
inline QColor blue()   { return QColor("#0A84FF"); }
inline QColor green()  { return QColor("#32d74b"); }
inline QColor amber()  { return QColor("#ff9f0a"); }
inline QColor red()    { return QColor("#ff453a"); }
inline QColor purple() { return QColor("#bf5af2"); }
inline QColor bg0()    { return QColor("#08080b"); }
inline QColor bg1()    { return QColor("#0e0e12"); }
inline QColor bg2()    { return QColor("#141418"); }
inline QColor bg3()    { return QColor("#1c1c22"); }
inline QColor t1()     { return QColor("#f0f0f5"); }
inline QColor t2()     { return QColor(255,255,255,122); }
inline QColor t3()     { return QColor(255,255,255,51);  }
inline QColor border() { return QColor(255,255,255,15);  }

// Typography
inline QFont uiFont(int size = 13, int weight = QFont::Normal) {
    QFont f;
    f.setFamily("Segoe UI");
    f.setPointSize(size);
    f.setWeight(static_cast<QFont::Weight>(weight));
    f.setHintingPreference(QFont::PreferNoHinting);
    return f;
}

inline QFont monoFont(int size = 12) {
    QFont f;
    f.setFamily("Consolas");
    f.setPointSize(size);
    return f;
}

// Master stylesheet
inline QString stylesheet() {
    return R"(
QWidget {
    background: transparent;
    color: #f0f0f5;
    font-family: 'Segoe UI';
    font-size: 13px;
    border: none;
    outline: none;
}
QScrollBar:vertical {
    background: transparent;
    width: 4px;
    margin: 0;
}
QScrollBar::handle:vertical {
    background: rgba(255,255,255,0.1);
    border-radius: 2px;
    min-height: 24px;
}
QScrollBar::handle:vertical:hover {
    background: rgba(255,255,255,0.18);
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }

QScrollBar:horizontal {
    background: transparent;
    height: 4px;
}
QScrollBar::handle:horizontal {
    background: rgba(255,255,255,0.1);
    border-radius: 2px;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }

QToolTip {
    background: #1c1c22;
    color: #f0f0f5;
    border: 1px solid rgba(255,255,255,0.12);
    border-radius: 6px;
    padding: 4px 8px;
    font-size: 12px;
}
QMenu {
    background: #1c1c22;
    border: 1px solid rgba(255,255,255,0.1);
    border-radius: 10px;
    padding: 4px;
}
QMenu::item {
    padding: 7px 16px;
    border-radius: 6px;
    color: #f0f0f5;
    font-size: 13px;
}
QMenu::item:selected {
    background: rgba(10,132,255,0.2);
}
QMenu::separator {
    height: 1px;
    background: rgba(255,255,255,0.08);
    margin: 4px 8px;
}
    )";
}

} // namespace Theme
