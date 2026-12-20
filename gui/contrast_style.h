//
// The style the window uses: the one Qt picks, with an edge on check boxes and radio buttons that stands out.
//

#ifndef SETSMITH_CONTRAST_STYLE_H
#define SETSMITH_CONTRAST_STYLE_H

#include <QProxyStyle>

class contrast_style : public QProxyStyle {
    Q_OBJECT

public:
    // over the style of the application
    contrast_style();

    // over the given style, which it takes
    explicit contrast_style(QStyle* base);

    void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget = nullptr) const override;
};

#endif //SETSMITH_CONTRAST_STYLE_H
