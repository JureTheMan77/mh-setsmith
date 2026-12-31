#include "vendor_words.h"

#include <algorithm>
#include <cstdint>
#include <ranges>

#include <QLocale>
#include <QStringList>

#include "card_parts.h"
#include "cost_text.h"
#include "rank_words.h"
#include "source_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::farm_place;
    using user_data::food_kind;
    using user_data::meal_effect;
    using user_data::reference_book;
    using user_data::unlock_rule;

    QString quest_name(const reference_book& book, const int quest) {
        return QString::fromStdString(book.quest(quest).get_texts().get_name());
    }

    // "★3–★8" when these are all quests of the guild with these stars, empty otherwise
    QString whole_ranks(const reference_book& book, const std::vector<int>& quests) {
        const auto sign_of = [&book](const int quest) -> const user_data::quest_sign& { return book.quest(quest).get_sign(); };
        const auto [least, most] = std::ranges::minmax(quests, {}, [&](const int quest) { return sign_of(quest).get_stars(); });
        const auto belongs = [&](const user_data::quest_sign& sign) {
            return sign.get_giver() == user_data::quest_giver::guild && sign.get_stars() >= sign_of(least).get_stars() && sign.get_stars() <= sign_of(most).get_stars();
        };
        const auto all = std::ranges::count_if(book.get_quests() | std::views::values, [&](const user_data::quest_page& quest) { return belongs(quest.get_sign()); });
        if (all != std::ssize(quests) || !std::ranges::all_of(quests, [&](const int quest) { return belongs(sign_of(quest)); })) {
            return {};
        }
        return rank_words::stars(sign_of(least)) + u"–"_s + rank_words::stars(sign_of(most));
    }

    QString percent(const double value) {
        const QString text = QLocale().toString(value, 'f', 1);
        return text.endsWith(u'0') ? text.chopped(2) : text;
    }

    QString effect_text(const meal_effect effect) {
        switch (effect) {
            case meal_effect::attack: return qtTrId("meal.attack");
            case meal_effect::defence: return qtTrId("meal.defence");
            case meal_effect::health: return qtTrId("meal.health");
            case meal_effect::stamina: return qtTrId("meal.stamina");
            case meal_effect::fire: return qtTrId("meal.fire");
            case meal_effect::water: return qtTrId("meal.water");
            case meal_effect::thunder: return qtTrId("meal.thunder");
            case meal_effect::ice: return qtTrId("meal.ice");
            case meal_effect::dragon: return qtTrId("meal.dragon");
        }
        return {};
    }
}

std::vector<condition_line> vendor_words::conditions(const reference_book& book, const std::optional<unlock_rule>& after) {
    if (!after) {
        return {{table_cell::quiet({}), table_cell::quiet({})}};
    }
    const std::vector<int>& quests = after->get_quests();
    if (quests.size() > 2) {
        if (const QString ranks = whole_ranks(book, quests); !ranks.isEmpty()) {
            return {{table_cell::quiet(qtTrId("vendor.after-all").arg(ranks)), table_cell::quiet({})}};
        }
        QStringList names;
        for (const int quest : quests) {
            names << quest_name(book, quest) + u" ("_s + rank_words::place(book.quest(quest).get_sign()) + u")"_s;
        }
        return {{table_cell::quiet(qtTrId("vendor.after-quests").arg(quests.size())).with_tip(names.join(u'\n')), table_cell::quiet({})}};
    }
    std::vector<condition_line> out;
    for (const int quest : quests) {
        const QString words = out.empty() ? qtTrId("vendor.after") : after->is_any() ? qtTrId("vendor.or") : qtTrId("vendor.and");
        out.push_back({table_cell::link(words.arg(quest_name(book, quest)), {user_data::reference_kind::quest, quest}), table_cell::quiet(rank_words::place(book.quest(quest).get_sign()))});
    }
    return out;
}

std::vector<condition_line> vendor_words::gift_conditions(const reference_book& book, const std::optional<unlock_rule>& after) {
    if (!after) {
        return {{table_cell::quiet(qtTrId("vendor.unknown")), table_cell::quiet({})}};
    }
    return conditions(book, after);
}

QString vendor_words::stage(const reference_book& book, const std::optional<unlock_rule>& after) {
    if (!after) {
        return qtTrId("vendor.from-start");
    }
    QString out;
    for (const condition_line& line : conditions(book, after)) {
        const QString one = line.where.get_text().isEmpty() ? line.when.get_text() : line.when.get_text() + u" ("_s + line.where.get_text() + u")"_s;
        out += out.isEmpty() ? one.left(1).toUpper() + one.mid(1) : u" "_s + one;
    }
    return out;
}

QString vendor_words::price(const user_data::shop_row& row) {
    const QString most = money_text(static_cast<std::uint64_t>(row.get_price()));
    return row.get_least_price() == row.get_price() ? most : QLocale().toString(row.get_least_price()) + u"–"_s + most;
}

QString vendor_words::points(const int value) {
    return qtTrId("vendor.points").arg(QLocale().toString(value));
}

QString vendor_words::chance(const double least, const double most) {
    const QString last = percent(most);
    const QString first = percent(least);
    return (first == last ? last : first + u"–"_s + last) + u"%"_s;
}

QString vendor_words::farm_name(const farm_place place) {
    switch (place) {
        case farm_place::mine: return qtTrId("farm.mine");
        case farm_place::bugs: return qtTrId("farm.bugs");
        case farm_place::net: return qtTrId("farm.net");
        case farm_place::field: return qtTrId("farm.field");
        case farm_place::field_red: return qtTrId("farm.field-red");
        case farm_place::field_green: return qtTrId("farm.field-green");
        case farm_place::field_yellow: return qtTrId("farm.field-yellow");
    }
    return {};
}

QString vendor_words::food_name(const food_kind kind) {
    switch (kind) {
        case food_kind::meat: return qtTrId("food.meat");
        case food_kind::vegetable: return qtTrId("food.vegetable");
        case food_kind::fish: return qtTrId("food.fish");
        case food_kind::bran: return qtTrId("food.bran");
        case food_kind::fruit: return qtTrId("food.fruit");
        case food_kind::milk: return qtTrId("food.milk");
        case food_kind::drink: return qtTrId("food.drink");
    }
    return {};
}

QString vendor_words::effects(const user_data::meal_row& meal) {
    QStringList out;
    for (const auto& [effect, value] : meal.get_effects()) {
        out << effect_text(effect).arg(card_parts::signed_number(value));
    }
    return out.join(u", "_s);
}
