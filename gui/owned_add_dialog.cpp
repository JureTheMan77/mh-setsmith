#include "owned_add_dialog.h"

#include <map>

#include <QDialogButtonBox>
#include <QPushButton>
#include <QVBoxLayout>

#include "checked_list.h"
#include "owned_item.h"

owned_add_dialog::owned_add_dialog(const owned_kind kind, const std::vector<std::pair<std::string, QIcon>>& missing, QWidget* parent) : QDialog(parent) {
    QString title;
    QString hint;
    switch (kind) {
        case owned_kind::material: title = qtTrId("owned.add-materials"), hint = qtTrId("leave-out.find-material"); break;
        case owned_kind::decoration: title = qtTrId("owned.add-decorations"), hint = qtTrId("leave-out.find-decoration"); break;
        case owned_kind::armor: title = qtTrId("owned.add-armor"), hint = qtTrId("leave-out.find-piece"); break;
        case owned_kind::weapon: title = qtTrId("owned.add-weapons"), hint = qtTrId("weapon.find"); break;
    }
    setWindowTitle(title);
    setAttribute(Qt::WA_DeleteOnClose);
    list = new checked_list(hint, this);
    std::vector<std::string> names;
    std::map<std::string, QIcon> icons;
    for (const auto& [name, icon] : missing) {
        names.push_back(name);
        icons.emplace(name, icon);
    }
    list->set_names(names);
    if (kind == owned_kind::material || kind == owned_kind::decoration) {
        list->set_counted(HIGHEST_COUNT);
    }
    list->set_icons([&icons](const std::string& name) { return icons.at(name); });
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    buttons->setObjectName("add_buttons");
    add = buttons->addButton(qtTrId("common.add"), QDialogButtonBox::AcceptRole);
    add->setObjectName("add_chosen");
    add->setIcon(QIcon::fromTheme("list-add"));
    add->setDefault(true);
    add->setEnabled(false);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(list, 1);
    layout->addWidget(buttons);
    // room for a long name and a screen of rows
    resize(fontMetrics().averageCharWidth() * 44, fontMetrics().height() * 30);

    connect(list, &checked_list::toggled, this, [this] { add->setEnabled(!list->checked().empty()); });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    list->focus_filter();
}

std::vector<std::pair<std::string, int>> owned_add_dialog::chosen() const {
    std::vector<std::pair<std::string, int>> out;
    for (const std::string& name : list->checked()) {
        out.emplace_back(name, list->count_of(name));
    }
    return out;
}
