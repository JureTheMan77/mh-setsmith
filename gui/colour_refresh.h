#ifndef SETSMITH_COLOUR_REFRESH_H
#define SETSMITH_COLOUR_REFRESH_H

class QWidget;

// sets the own colours of the widget and of everything below it again from the application palette, a style sheet hides a palette change from them
void recolour_tree(QWidget* root);

#endif //SETSMITH_COLOUR_REFRESH_H
