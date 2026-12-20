#include "colour_refresh.h"

#include <QWidget>

#include "recolourable.h"

void recolour_tree(QWidget* root) {
    QList<QWidget*> widgets = root->findChildren<QWidget*>();
    widgets.prepend(root);
    for (QWidget* widget : widgets) {
        if (auto* own = dynamic_cast<recolourable*>(widget)) {
            own->refresh_colours();
        }
        else if (!widget->styleSheet().isEmpty()) {
            // a sheet keeps the palette the widget had, the same sheet again takes the new one
            widget->setStyleSheet(widget->styleSheet());
        }
        widget->update();
    }
}
