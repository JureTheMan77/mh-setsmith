//
// The most characters a typed name of a saved set or search has.
//

#ifndef SETSMITH_NAME_LENGTH_H
#define SETSMITH_NAME_LENGTH_H

class QLineEdit;
class QString;

inline constexpr int NAME_LENGTH = 64;

// a longer name the program fills in stays whole, it was saved before the limit or is a suggested one
void show_whole_name(QLineEdit* field, const QString& name);

#endif //SETSMITH_NAME_LENGTH_H
