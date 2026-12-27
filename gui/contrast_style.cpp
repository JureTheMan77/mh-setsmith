#include "contrast_style.h"

#include <QApplication>
#include <QFrame>
#include <QPainter>
#include <QStyleOption>

#include "card_colours.h"

contrast_style::contrast_style() = default;

contrast_style::contrast_style(QStyle* base) : QProxyStyle(base) {
}

void contrast_style::drawPrimitive(const PrimitiveElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const {
    const bool box = element == PE_IndicatorCheckBox || element == PE_IndicatorItemViewItemCheck;
    // other styles draw an edge that shows, a disabled one need not stand out
    if ((!box && element != PE_IndicatorRadioButton) || !(option->state & State_Enabled) || baseStyle()->name().compare("fusion", Qt::CaseInsensitive) != 0) {
        QProxyStyle::drawPrimitive(element, option, painter, widget);
        return;
    }
    const surface on = element == PE_IndicatorItemViewItemCheck ? surface::view : surface::window;
    const QColor edge = muted_colour(QApplication::palette(), on);
    if (box) {
        QProxyStyle::drawPrimitive(element, option, painter, widget);
        // over the edge of Fusion, which follows the colour scheme of the desktop and not the palette
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, false);
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(edge, 1));
        painter->drawRect(QRectF(option->rect).adjusted(0.5, 0.5, -0.5, -0.5));
        painter->restore();
        return;
    }
    // Fusion draws the ring in Window darker by 140 and a little translucent
    if (const auto* button = qstyleoption_cast<const QStyleOptionButton*>(option)) {
        QStyleOptionButton copy(*button);
        copy.palette.setColor(QPalette::Window, edge.lighter(140));
        QProxyStyle::drawPrimitive(element, &copy, painter, widget);
    }
    else {
        QStyleOption copy(*option);
        copy.palette.setColor(QPalette::Window, edge.lighter(140));
        QProxyStyle::drawPrimitive(element, &copy, painter, widget);
    }
}

int contrast_style::styleHint(const StyleHint hint, const QStyleOption* option, const QWidget* widget, QStyleHintReturn* returned) const {
    if (hint == SH_ComboBox_Popup) {
        // a list opened as a menu does not keep to maxVisibleItems
        return 0;
    }
    if (hint == SH_ComboBox_PopupFrameStyle) {
        // an edge, the list lies over tables of the same colour
        return static_cast<int>(QFrame::StyledPanel) | static_cast<int>(QFrame::Raised);
    }
    return QProxyStyle::styleHint(hint, option, widget, returned);
}
