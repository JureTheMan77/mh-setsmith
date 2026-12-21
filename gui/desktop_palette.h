//
// Keeps the palette of the application in the light or dark scheme of the desktop. The themes Qt has for Linux desktops
// compute their palette only once, so a scheme the desktop reports or changes later leaves it as it was (Qt 6.12).
//

#ifndef SETSMITH_DESKTOP_PALETTE_H
#define SETSMITH_DESKTOP_PALETTE_H

#include <QObject>
#include <QPalette>

class desktop_palette : public QObject {
    Q_OBJECT

private:
    // the application has a palette from here, not the one of its theme
    bool replaced = false;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

public:
    // follows the desktop as long as it lives, under the application
    explicit desktop_palette(QObject* parent = nullptr);

    // takes the palette of the style where the one of the theme is not in the scheme
    void match(Qt::ColorScheme scheme, const QPalette& of_style);
};

#endif //SETSMITH_DESKTOP_PALETTE_H
