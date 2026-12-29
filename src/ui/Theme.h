#pragma once

#include "core/AppSettings.h"

#include <QColor>
#include <QPalette>
#include <QString>

// Design system. Light and dark palettes share one stylesheet template.
namespace Theme {

struct Colors {
    QString window, surface, text, muted, border;
    QString sidebar, sidebarHover, accent, accentHover;
    QString inputBg, altRow, header, selection;
    QString secondaryBg, secondaryHover, danger, dangerHover;
    QString hint, good, bad;
};

inline Colors lightColors() {
    return Colors{"#f3f4f6", "#ffffff", "#111827", "#6b7280", "#e5e7eb",
                  "#111827", "#1f2937", "#2563eb", "#1d4ed8",
                  "#ffffff", "#f9fafb", "#f9fafb", "#dbeafe",
                  "#ffffff", "#f9fafb", "#dc2626", "#b91c1c",
                  "#6b7280", "#15803d", "#b91c1c"};
}

inline Colors darkColors() {
    return Colors{"#0a0a0a", "#141414", "#f3f4f6", "#9ca3af", "#2e2e2e",
                  "#000000", "#1c1c1c", "#2563eb", "#3b82f6",
                  "#1c1c1c", "#1a1a1a", "#1c1c1c", "#1e3a8a",
                  "#1c1c1c", "#262626", "#dc2626", "#ef4444",
                  "#9ca3af", "#4ade80", "#f87171"};
}

// Colours for the mode currently selected in Settings.
inline Colors colors() { return AppSettings::darkMode ? darkColors() : lightColors(); }

inline QString styleSheet() {
    const Colors c = colors();
    QString qss = QString::fromUtf8(R"QSS(
QWidget#central { background: @window@; }
QLabel { color: @text@; font-size: 13px; }

QFrame#sidebar { background: @sidebar@; }
QLabel#brand { color: #ffffff; font-size: 20px; font-weight: 700; padding: 22px 22px 18px 22px; }
QListWidget#nav { background: transparent; border: none; color: #d1d5db; font-size: 14px; outline: 0; }
QListWidget#nav::item { padding: 12px 18px; border-radius: 8px; margin: 2px 12px; }
QListWidget#nav::item:hover { background: @sidebarHover@; }
QListWidget#nav::item:selected { background: @accent@; color: #ffffff; }

QFrame#topbar { background: @surface@; border-bottom: 1px solid @border@; }
QLabel#pageTitle { font-size: 20px; font-weight: 700; color: @text@; }

QFrame#card { background: @surface@; border: 1px solid @border@; border-radius: 12px; }
QLabel#kpiTitle { color: @muted@; font-size: 12px; font-weight: 600; }
QLabel#kpiValue { color: @text@; font-size: 22px; font-weight: 700; }
QLabel#sectionTitle { color: @text@; font-size: 14px; font-weight: 600; }
QLabel#muted { color: @muted@; font-size: 12px; }
QLabel#hint { color: @hint@; font-size: 12px; font-style: italic; }

QPushButton { background: @accent@; color: #ffffff; border: none; border-radius: 8px;
              padding: 8px 14px; font-weight: 600; }
QPushButton:hover { background: @accentHover@; }
QPushButton:pressed { background: @accentHover@; }
QPushButton:disabled { background: @border@; color: @muted@; }
QPushButton#secondary { background: @secondaryBg@; color: @text@; border: 1px solid @border@; }
QPushButton#secondary:hover { background: @secondaryHover@; }
QPushButton#danger { background: @danger@; }
QPushButton#danger:hover { background: @dangerHover@; }

QLineEdit, QComboBox, QSpinBox, QDateEdit {
    background: @inputBg@; color: @text@; border: 1px solid @border@; border-radius: 8px;
    padding: 6px 8px; min-height: 22px; selection-background-color: @selection@; }
QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDateEdit:focus { border: 1px solid @accent@; }
QComboBox QAbstractItemView { background: @surface@; color: @text@; selection-background-color: @selection@; }

QCheckBox { color: @text@; spacing: 6px; }
QDialog { background: @window@; }

QTableWidget { background: @surface@; border: 1px solid @border@; border-radius: 8px;
               alternate-background-color: @altRow@; color: @text@; gridline-color: @border@;
               selection-background-color: @selection@; selection-color: @text@; }
QHeaderView::section { background: @header@; color: @text@; padding: 8px;
                       border: none; border-bottom: 1px solid @border@; font-weight: 600; }

QListWidget { background: @surface@; border: none; color: @text@; }
QListWidget::item { padding: 8px; border-bottom: 1px solid @border@; }

QStatusBar { background: @surface@; color: @muted@; border-top: 1px solid @border@; }
)QSS");

    qss.replace(QStringLiteral("@window@"), c.window)
        .replace(QStringLiteral("@surface@"), c.surface)
        .replace(QStringLiteral("@text@"), c.text)
        .replace(QStringLiteral("@muted@"), c.muted)
        .replace(QStringLiteral("@border@"), c.border)
        .replace(QStringLiteral("@sidebar@"), c.sidebar)
        .replace(QStringLiteral("@sidebarHover@"), c.sidebarHover)
        .replace(QStringLiteral("@accent@"), c.accent)
        .replace(QStringLiteral("@accentHover@"), c.accentHover)
        .replace(QStringLiteral("@inputBg@"), c.inputBg)
        .replace(QStringLiteral("@altRow@"), c.altRow)
        .replace(QStringLiteral("@header@"), c.header)
        .replace(QStringLiteral("@selection@"), c.selection)
        .replace(QStringLiteral("@secondaryBg@"), c.secondaryBg)
        .replace(QStringLiteral("@secondaryHover@"), c.secondaryHover)
        .replace(QStringLiteral("@danger@"), c.danger)
        .replace(QStringLiteral("@dangerHover@"), c.dangerHover)
        .replace(QStringLiteral("@hint@"), c.hint);
    return qss;
}

// Palette for widgets that ignore the stylesheet (text, placeholders, selections).
inline QPalette palette() {
    const Colors c = colors();
    QPalette p;
    p.setColor(QPalette::Window, QColor(c.window));
    p.setColor(QPalette::WindowText, QColor(c.text));
    p.setColor(QPalette::Base, QColor(c.inputBg));
    p.setColor(QPalette::AlternateBase, QColor(c.altRow));
    p.setColor(QPalette::Text, QColor(c.text));
    p.setColor(QPalette::PlaceholderText, QColor(c.muted));
    p.setColor(QPalette::Button, QColor(c.surface));
    p.setColor(QPalette::ButtonText, QColor(c.text));
    p.setColor(QPalette::Highlight, QColor(c.accent));
    p.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    p.setColor(QPalette::ToolTipBase, QColor(c.surface));
    p.setColor(QPalette::ToolTipText, QColor(c.text));
    return p;
}

}  // namespace Theme
