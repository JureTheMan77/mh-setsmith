#include "desktop_palette.h"

#include <QApplication>
#include <QEvent>
#include <QStyle>
#include <QStyleHints>

namespace {
    bool is_dark(const QPalette& palette) {
        return palette.color(QPalette::Window).lightness() < palette.color(QPalette::WindowText).lightness();
    }
}

desktop_palette::desktop_palette(QObject* parent) : QObject(parent) {
    QCoreApplication::instance()->installEventFilter(this);
}

bool desktop_palette::eventFilter(QObject* watched, QEvent* event) {
    // the application hears of it after Qt has asked the theme for its palette
    if (event->type() == QEvent::ThemeChange && watched == QCoreApplication::instance()) {
        match(QGuiApplication::styleHints()->colorScheme(), QApplication::style()->standardPalette());
    }
    return QObject::eventFilter(watched, event);
}

void desktop_palette::match(const Qt::ColorScheme scheme, const QPalette& of_style) {
    if (replaced) {
        // an empty palette brings back the one of the theme
        QApplication::setPalette(QPalette());
        replaced = false;
    }
    const bool dark = scheme == Qt::ColorScheme::Dark;
    if (scheme != Qt::ColorScheme::Unknown && is_dark(QApplication::palette()) != dark && is_dark(of_style) == dark) {
        QApplication::setPalette(of_style);
        replaced = true;
    }
}
