#include "ui/Theme.h"

#include <QApplication>
#include <QColor>
#include <QFont>
#include <QPalette>

namespace djv::theme {

QString accentColor()
{
    return QStringLiteral("#5B8CFF");
}

QString dangerColor()
{
    return QStringLiteral("#FF5C7A");
}

QString successColor()
{
    return QStringLiteral("#3ED598");
}

QString mutedColor()
{
    return QStringLiteral("#93A0B4");
}

QString cardStyle()
{
    return QStringLiteral("QFrame#Card { background: #171B22; border: 1px solid #252B35;"
                          " border-radius: 12px; }");
}

void apply(QApplication& app)
{
    app.setStyle(QStringLiteral("Fusion"));

    QPalette palette;
    palette.setColor(QPalette::Window, QColor(QStringLiteral("#0E1116")));
    palette.setColor(QPalette::WindowText, QColor(QStringLiteral("#E9EEF6")));
    palette.setColor(QPalette::Base, QColor(QStringLiteral("#141920")));
    palette.setColor(QPalette::AlternateBase, QColor(QStringLiteral("#1A2029")));
    palette.setColor(QPalette::Text, QColor(QStringLiteral("#E9EEF6")));
    palette.setColor(QPalette::Button, QColor(QStringLiteral("#1D232C")));
    palette.setColor(QPalette::ButtonText, QColor(QStringLiteral("#E9EEF6")));
    palette.setColor(QPalette::Highlight, QColor(accentColor()));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::ToolTipBase, QColor(QStringLiteral("#1D232C")));
    palette.setColor(QPalette::ToolTipText, QColor(QStringLiteral("#E9EEF6")));
    palette.setColor(QPalette::PlaceholderText, QColor(QStringLiteral("#6C7A90")));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor(QStringLiteral("#5A6678")));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(QStringLiteral("#5A6678")));
    app.setPalette(palette);

    QFont font = app.font();
    font.setPointSizeF(font.pointSizeF() > 0 ? font.pointSizeF() : 10.0);
    app.setFont(font);

    app.setStyleSheet(QStringLiteral(R"(
        QWidget { color: #E9EEF6; font-size: 13px; }
        QMainWindow, QWidget#Root { background: #0E1116; }
        QFrame#Sidebar { background: #11161D; border-right: 1px solid #1E242E; }
        QLabel#Logo { font-size: 18px; font-weight: 700; letter-spacing: 2px; color: #FFFFFF; }
        QLabel#LogoAccent { color: #5B8CFF; font-size: 18px; font-weight: 700; letter-spacing: 2px; }
        QLabel#PageTitle { font-size: 22px; font-weight: 700; }
        QLabel#PageSubtitle { color: #93A0B4; font-size: 12px; }
        QLabel#CardTitle { color: #93A0B4; font-size: 11px; font-weight: 600; letter-spacing: 1px; }
        QLabel#BigValue { font-size: 26px; font-weight: 700; }
        QLabel#Muted { color: #93A0B4; }
        QLabel#Chip { background: #1D2530; border: 1px solid #2A3240; border-radius: 10px;
                      padding: 2px 10px; color: #B9C4D4; font-size: 11px; }
        QFrame#Card { background: #171B22; border: 1px solid #252B35; border-radius: 12px; }
        QFrame#Divider { background: #212833; max-height: 1px; border: none; }
        QPushButton { background: #1D232C; border: 1px solid #2A3240; border-radius: 8px;
                      padding: 7px 14px; }
        QPushButton:hover { background: #232B36; }
        QPushButton:pressed { background: #2B3442; }
        QPushButton:disabled { color: #5A6678; border-color: #232A34; }
        QPushButton#Primary { background: #5B8CFF; border: none; color: #0B0F14; font-weight: 700; }
        QPushButton#Primary:hover { background: #6E9BFF; }
        QPushButton#Primary:disabled { background: #2C3A55; color: #7C8DA3; }
        QPushButton#Danger { color: #FF5C7A; border-color: #4A2630; }
        QPushButton#Danger:hover { background: #2A1B21; }
        QPushButton#NavButton { background: transparent; border: none; text-align: left;
                                padding: 9px 14px; border-radius: 8px; color: #B9C4D4; }
        QPushButton#NavButton:hover { background: #1A2029; color: #FFFFFF; }
        QPushButton#NavButton:checked { background: #1D2634; color: #FFFFFF; font-weight: 600;
                                        border-left: 3px solid #5B8CFF; }
        QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QKeySequenceEdit, QPlainTextEdit, QTextEdit {
            background: #12171E; border: 1px solid #2A3240; border-radius: 8px; padding: 6px 9px;
            selection-background-color: #33466B; }
        QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus,
        QKeySequenceEdit:focus { border-color: #5B8CFF; }
        QComboBox QAbstractItemView { background: #141A22; border: 1px solid #2A3240;
                                      selection-background-color: #243043; }
        QListWidget, QTableWidget, QTreeWidget { background: #12171E; border: 1px solid #232A34;
                                                 border-radius: 10px; outline: none; }
        QListWidget::item { padding: 8px 10px; border-bottom: 1px solid #1B2129; }
        QListWidget::item:selected { background: #1E2A3D; }
        QHeaderView::section { background: #171D25; border: none; padding: 7px 8px;
                               color: #93A0B4; font-size: 11px; }
        QTableWidget::item:selected { background: #1E2A3D; }
        QSlider::groove:horizontal { height: 4px; background: #232A34; border-radius: 2px; }
        QSlider::sub-page:horizontal { background: #5B8CFF; border-radius: 2px; }
        QSlider::handle:horizontal { width: 14px; height: 14px; margin: -6px 0; border-radius: 7px;
                                     background: #E9EEF6; }
        QCheckBox { spacing: 8px; }
        QCheckBox::indicator { width: 16px; height: 16px; border-radius: 4px;
                               border: 1px solid #39435A; background: #12171E; }
        QCheckBox::indicator:checked { background: #5B8CFF; border-color: #5B8CFF; }
        QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
        QScrollBar::handle:vertical { background: #2C3542; border-radius: 5px; min-height: 30px; }
        QScrollBar::add-line, QScrollBar::sub-line { height: 0; }
        QStatusBar { background: #0F141A; border-top: 1px solid #1E242E; color: #93A0B4; }
        QToolTip { background: #1D232C; color: #E9EEF6; border: 1px solid #2A3240; padding: 4px; }
    )"));
}

} // namespace djv::theme
