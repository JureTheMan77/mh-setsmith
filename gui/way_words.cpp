#include "way_words.h"

#include <optional>
#include <stdexcept>
#include <variant>

#include "common/felyne_quests.h"
#include "user_data/weapon_paths.h"

namespace {
    using data_structures::piece_choice;
    using data_structures::step_kind;

    QString kind_text(const step_kind kind) {
        switch (kind) {
            case step_kind::owned: return qtTrId("way.owned");
            case step_kind::forge: return qtTrId("way.forge");
            case step_kind::ticket: return qtTrId("way.ticket");
            case step_kind::felyne: return qtTrId("way.felyne");
            case step_kind::draw: return way_words::draw_name();
            case step_kind::upgrade: break;
        }
        throw std::invalid_argument("A path cannot start with an upgrade");
    }

    QString capital(QString text) {
        if (!text.isEmpty()) {
            text[0] = text[0].toUpper();
        }
        return text;
    }

    QString path_name(const data_structures::weapon_tree& weapons, const user_data::weapon_path& path) {
        const int start = path.get_chain().at(path.get_start_index());
        return qtTrId("way.from", static_cast<int>(path.get_chain().size() - 1 - path.get_start_index()))
            .arg(QString::fromStdString(user_data::weapon_by_id(weapons, start).get_name()), way_words::start_text(weapons, start, path.get_start()));
    }

    // the first of a kind has no number
    QString piece_name(const user_data::cost_row& row, const std::size_t index) {
        const step_kind kind = std::get<piece_choice>(row.get_options().at(index).get_way()).get_kind();
        int position = 1;
        for (std::size_t before = 0; before < index; before++) {
            position += std::get<piece_choice>(row.get_options().at(before).get_way()).get_kind() == kind ? 1 : 0;
        }
        const QString name = capital(kind_text(kind));
        return position > 1 ? qtTrId("way.numbered").arg(name).arg(position) : name;
    }
}

QString way_words::draw_name() {
    return QStringLiteral("??????");
}

QString way_words::start_text(const data_structures::weapon_tree& weapons, const int weapon_id, const step_kind kind) {
    const std::optional<data_structures::weapon_draw> draw = kind == step_kind::draw ? weapons.draw_of(weapon_id) : std::nullopt;
    return draw ? qtTrId("way.draw").arg(QString::fromStdString(draw->get_stone().get_item_name())).arg(draw->get_chance()) : kind_text(kind);
}

QString way_words::start_name(const data_structures::weapon_tree& weapons, const int weapon_id, const step_kind kind) {
    return capital(start_text(weapons, weapon_id, kind));
}

QString way_words::option_name(const data_structures::weapon_tree& weapons, const user_data::cost_row& row, const std::size_t index) {
    const user_data::cost_way& way = row.get_options().at(index).get_way();
    if (const auto* path = std::get_if<user_data::weapon_path>(&way)) {
        return path_name(weapons, *path);
    }
    if (std::holds_alternative<piece_choice>(way)) {
        return piece_name(row, index);
    }
    const QString recipe = qtTrId("way.recipe");
    return row.get_options().size() > 1 ? qtTrId("way.numbered").arg(recipe).arg(index + 1) : recipe;
}

QString way_words::made_amount(const user_data::item_combination& one) {
    return one.get_least() == one.get_most() ? QString::number(one.get_most()) : QStringLiteral("%1–%2").arg(one.get_least()).arg(one.get_most());
}

QString way_words::after_last_quest(const user_data::loaded_game& game) {
    const std::optional<std::string> name = game.quest_name(common::LAST_QUEST);
    return qtTrId("stat.after-quest").arg(name ? QString::fromStdString(*name) : qtTrId("stat.the-last-quest"));
}
