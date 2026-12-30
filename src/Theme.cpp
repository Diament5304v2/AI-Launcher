#include "Theme.h"
#include <QApplication>
#include <QColor>
#include <QFont>
#include <QFontDatabase>
#include <QPalette>
#include <QStyleFactory>

namespace {
QString bundledFontFamily() {
    QString family;
    for (const char* weight : {"Regular", "Medium", "SemiBold", "Bold"}) {
        const int id = QFontDatabase::addApplicationFont(QString(":/fonts/Inter-%1.otf").arg(weight));
        const auto families = QFontDatabase::applicationFontFamilies(id);
        if (family.isEmpty() && !families.isEmpty()) family = families.first();
    }
    return family;
}
QPalette darkPalette() {
    QPalette p;
    const QColor window("#101320"), surface("#202539"), button("#242a40"), text("#e7e9f4"), muted("#a0a8c0");
    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, surface);
    p.setColor(QPalette::AlternateBase, button);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::PlaceholderText, muted);
    p.setColor(QPalette::Button, button);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::ToolTipBase, button);
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::Highlight, QColor("#6a55d9"));
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::Link, QColor("#a99bff"));
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, QColor("#7c849e"));
    return p;
}
const char* styleSheet = R"CSS(
    QMainWindow, QDialog { background: #101320; }
    QFrame#sidebar { background: #151929; border: none; border-right: 1px solid #292e43; }
    QFrame#panel { background: #1a1e30; border: 1px solid #30364e; border-radius: 12px; }
    QLabel[role="brand"] { font-size: 20px; font-weight: 700; color: #f5f3ff; }
    QLabel[role="muted"] { color: #a0a8c0; font-size: 13px; }
    QLabel[role="title"] { font-size: 28px; font-weight: 700; color: #f3f2ff; }
    QLabel[role="section"] { font-size: 17px; font-weight: 600; color: #f1efff; }
    QLabel[role="eyebrow"] { color: #a99bff; font-size: 11px; font-weight: 700; letter-spacing: 1px; }
    QPushButton { background: #262c44; color: #e7e9f4; border: 1px solid #454e6d; border-radius: 8px; padding: 8px 16px; min-height: 20px; font-weight: 600; }
    QPushButton:hover { background: #333a54; border-color: #636e94; }
    QPushButton:pressed { background: #20253a; }
    QPushButton:focus { border: 1px solid #c6baff; }
    QPushButton:disabled { color: #7c849e; background: #1e2334; border-color: #2b3146; }
    QPushButton[variant="primary"] { background: #6a55d9; color: #ffffff; border-color: #8e7bf9; }
    QPushButton[variant="primary"]:hover { background: #7260e0; }
    QPushButton[variant="primary"]:pressed { background: #5a47c4; }
    QPushButton[variant="primary"]:disabled { background: #2f2a52; color: #9a94bd; border-color: #423a70; }
    QPushButton[variant="danger"]:hover { background: #4a2733; border-color: #c4576a; color: #ffd9de; }
    QPushButton#nav { border: 1px solid transparent; background: transparent; text-align: left; padding: 10px 12px; color: #b6bed4; font-weight: 500; }
    QPushButton#nav:hover { background: #242a40; color: #f3f0ff; }
    QPushButton#nav:checked { background: #30294f; border-color: #514484; color: #e4ddff; font-weight: 600; }
    QPushButton#nav:focus { border-color: #a99bff; }
    QPushButton#tab:checked { background: #30294f; border-color: #8e7bf9; color: #ffffff; }
    QLineEdit, QComboBox, QSpinBox { background: #202539; color: #e7e9f4; border: 1px solid #454e6d; border-radius: 8px; padding: 7px 10px; min-height: 20px; }
    QLineEdit:focus, QComboBox:focus, QSpinBox:focus { border-color: #a99bff; }
    QComboBox QAbstractItemView { background: #22273c; selection-background-color: #514484; }
    QPlainTextEdit { background: #0c0f19; border: 1px solid #30364e; border-radius: 8px; padding: 8px; }
    QProgressBar { background: #202539; border: 1px solid #454e6d; border-radius: 6px; text-align: center; min-height: 14px; }
    QProgressBar::chunk { background: #6a55d9; border-radius: 5px; }
    QScrollArea { border: none; }
    QScrollBar:vertical { background: transparent; width: 10px; margin: 0; }
    QScrollBar::handle:vertical { background: #414963; border-radius: 5px; min-height: 30px; }
    QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
    QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }
    QToolTip { background: #242a40; color: #e7e9f4; border: 1px solid #454e6d; padding: 4px 6px; }
)CSS";
}

void Theme::apply(QApplication& app) {
    app.setStyle(QStyleFactory::create("Fusion"));
    app.setPalette(darkPalette());
    const QString family = bundledFontFamily();
    QFont font = app.font();
    if (!family.isEmpty()) font.setFamily(family);
    font.setPixelSize(14);
    app.setFont(font);
    app.setStyleSheet(styleSheet);
}
