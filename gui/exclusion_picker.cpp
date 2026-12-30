#include "exclusion_picker.h"

#include <algorithm>

#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "checked_list.h"
#include "empty_state.h"
#include "exclusion_list.h"
#include "game_icons.h"

using namespace Qt::Literals::StringLiterals;

exclusion_picker::exclusion_picker(const exclusion_kind kind, exclusion_list* list, const QString& placeholder, QWidget* parent)
    : QWidget(parent), kind(kind), list(list) {
    names = new checked_list(placeholder, this);
    left_out = new QListWidget(this);
    left_out->setObjectName("left_out");
    left_out->setToolTip(qtTrId("leave-out.click-to-put-back"));

    auto* left_out_column = new QVBoxLayout;
    left_out_column->addWidget(new QLabel(qtTrId("leave-out.left-out"), this));
    left_out_pages = new QStackedWidget(this);
    left_out_pages->addWidget(left_out);
    empty = new empty_state(left_out_pages);
    empty->setObjectName("left_out_empty");
    left_out_pages->addWidget(empty);
    show_empty();
    left_out_column->addWidget(left_out_pages, 1);
    auto* layout = new QHBoxLayout(this);
    layout->addWidget(names, 3);
    layout->addLayout(left_out_column, 2);

    connect(names, &checked_list::toggled, this, &exclusion_picker::name_toggled);
    connect(left_out, &QListWidget::itemClicked, this, [this](const QListWidgetItem* item) {
        this->list->toggle(this->kind, item->data(Qt::UserRole).toString().toStdString());
    });
    connect(list, &exclusion_list::changed, this, &exclusion_picker::show_list);
}

void exclusion_picker::set_names(const std::vector<std::string>& all) {
    names->set_names(all);
    names->set_icons(icon_of);
    names->set_things(thing_of);
    show_list();
}

void exclusion_picker::set_things(std::function<std::optional<shown_thing>(const std::string&)> new_thing_of) {
    thing_of = std::move(new_thing_of);
    names->set_things(thing_of);
    show_list();
}

void exclusion_picker::name_toggled(const std::string& name, const bool checked) {
    if (checked != list->contains(kind, name)) {
        list->toggle(kind, name);
    }
    // a locked list keeps its names, so the check goes back
    show_list();
}

void exclusion_picker::show_list() {
    std::vector<std::string> sorted = list->names(kind);
    (void) names->set_checked(sorted);
    std::ranges::sort(sorted, [](const std::string& a, const std::string& b) {
        return QString::fromStdString(a).compare(QString::fromStdString(b), Qt::CaseInsensitive) < 0;
    });
    left_out->clear();
    for (const std::string& name : sorted) {
        auto* item = new QListWidgetItem(QString::fromStdString(name) + u" ✕"_s, left_out);
        item->setData(Qt::UserRole, QString::fromStdString(name));
        if (icon_of) {
            item->setIcon(icon_of(name));
        }
        if (const std::optional<shown_thing> thing = thing_of ? thing_of(name) : std::nullopt) {
            item->setData(GEAR_ROLE, QVariant::fromValue(*thing));
        }
    }
    left_out_pages->setCurrentIndex(sorted.empty() ? 1 : 0);
}

void exclusion_picker::set_icons(std::shared_ptr<const game_icons> new_icons, std::function<QIcon(const std::string&)> new_icon_of) {
    icons = std::move(new_icons);
    icon_of = std::move(new_icon_of);
    names->set_icons(icon_of);
    show_list();
    show_empty();
}

void exclusion_picker::show_empty() {
    icon_drawer icon;
    if (icons != nullptr && icons->has_icons()) {
        switch (kind) {
            case exclusion_kind::piece: icon = std::bind_front(&game_icons::piece, icons, data_structures::armor_piece_type::HELMET); break;
            case exclusion_kind::decoration: icon = std::bind_front(&game_icons::decoration, icons); break;
            case exclusion_kind::material: icon = std::bind_front(&game_icons::material, icons); break;
        }
    }
    empty->show_state(icon, qtTrId("leave-out.nothing"));
}
