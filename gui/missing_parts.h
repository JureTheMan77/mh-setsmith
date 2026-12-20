//
// What the cards of a saved set the game data cannot build share: the names it misses and its header
//

#ifndef SETSMITH_MISSING_PARTS_H
#define SETSMITH_MISSING_PARTS_H

#include <string>
#include <vector>

#include <QStringList>

#include "user_data/missing_name.h"
#include "user_data/saved_set.h"

class QHBoxLayout;
class QLabel;
class QWidget;

namespace missing_parts {
    // the missing names this set uses, each once; extra are more names it uses
    [[nodiscard]] std::vector<std::string> used_missing_names(const user_data::saved_set& set, const std::vector<user_data::missing_name>& missing,
                                                              const std::vector<std::string>& extra);

    // the header up to the arrow, title is a goal's name after the defence or nothing; gives the texts of the header
    [[nodiscard]] QStringList fill_header(QWidget* header, QHBoxLayout* row, const user_data::saved_set& set, const std::vector<std::string>& missing_names,
                                          QLabel* title);
}

#endif //SETSMITH_MISSING_PARTS_H
