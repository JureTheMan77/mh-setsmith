//
// Add… of the owned page: what the hunter lacks, to tick and add, materials and decorations with a count.
//

#ifndef SETSMITH_OWNED_ADD_DIALOG_H
#define SETSMITH_OWNED_ADD_DIALOG_H

#include <string>
#include <utility>
#include <vector>

#include <QDialog>
#include <QIcon>

#include "owned_kind.h"

class QPushButton;
class checked_list;

class owned_add_dialog : public QDialog {
    Q_OBJECT

private:
    checked_list* list = nullptr;
    QPushButton* add = nullptr;

public:
    // each name with its icon in the order of the list
    owned_add_dialog(owned_kind kind, const std::vector<std::pair<std::string, QIcon>>& missing, QWidget* parent = nullptr);

    // the ticked names in the order of the list with their counts, 1 for armor and weapons
    [[nodiscard]] std::vector<std::pair<std::string, int>> chosen() const;
};

#endif //SETSMITH_OWNED_ADD_DIALOG_H
