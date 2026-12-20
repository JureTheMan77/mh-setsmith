#include "contrast_style.h"

#include <QApplication>
#include <QPainter>
#include <QStyleOption>

#include "card_colours.h"

contrast_style::contrast_style() = default;

contrast_style::contrast_style(QStyle* base) : QProxyStyle(base) {
}

void contrast_style::drawPrimitive(const PrimitiveElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const {
    const bool indicator = element == PE_IndicatorRadioButton || element == PE_IndicatorCheckBox || element == PE_IndicatorItemViewItemCheck;
    // other styles draw an edge that shows, a disabled one need not stand out
    if (!indicator || !(option->state & State_Enabled) || baseStyle()->name().compare("fusion", Qt::CaseInsensitive) != 0) {
        QProxyStyle::drawPrimitive(element, option, painter, widget);
        return;
    }
    // Fusion draws the edge in Window darker by 140 and a little translucent, so it draws its own shape in the grey of text
    const QColor window = muted_colour(QApplication::palette()).lighter(140);
    if (const auto* item = qstyleoption_cast<const QStyleOptionViewItem*>(option)) {
        QStyleOptionViewItem copy(*item);
        copy.palette.setColor(QPalette::Window, window);
        QProxyStyle::drawPrimitive(element, &copy, painter, widget);
    }
    else if (const auto* button = qstyleoption_cast<const QStyleOptionButton*>(option)) {
        QStyleOptionButton copy(*button);
        copy.palette.setColor(QPalette::Window, window);
        QProxyStyle::drawPrimitive(element, &copy, painter, widget);
    }
    else {
        QStyleOption copy(*option);
        copy.palette.setColor(QPalette::Window, window);
        QProxyStyle::drawPrimitive(element, &copy, painter, widget);
    }
}
