//
// Add… of the owned page: the pieces or weapons the hunter lacks, to tick and add.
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
    // armor or weapons, each name with its icon in the order of the list
    owned_add_dialog(owned_kind kind, const std::vector<std::pair<std::string, QIcon>>& missing, QWidget* parent = nullptr);

    // the ticked names in the order of the list
    [[nodiscard]] std::vector<std::string> chosen() const;
};

#endif //SETSMITH_OWNED_ADD_DIALOG_H
