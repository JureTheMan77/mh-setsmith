#include "missing_card.h"

#include <utility>

#include "card_parts.h"
#include "missing_body.h"
#include "missing_parts.h"

missing_card::missing_card(const user_data::saved_set& set, const std::vector<user_data::missing_name>& missing, std::shared_ptr<const game_icons> icons,
                           QWidget* parent)
    : set_card(parent), set(set), missing_names(missing_parts::used_missing_names(set, missing, {})), icons(card_parts::or_none(std::move(icons))) {
    for (const QString& text : missing_parts::fill_header(header_widget(), header_row(), set, missing_names, nullptr)) {
        keep_header_text(text);
    }
    end_header();
}

QWidget* missing_card::build_body() {
    return new missing_body(set, missing_names, icons, nullptr, this);
}
