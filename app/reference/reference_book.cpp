#include "reference_book.h"

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include "db/controller.h"

namespace {
    using user_data::chance_row;
    using user_data::guide_rank;
    using user_data::quest_giver;
    using user_data::reward_kind;
    using user_data::supply_row;

    constexpr int FRAMES_A_MINUTE = 30 * 60;

    template <typename Value, std::size_t Count>
    Value named(const std::array<std::pair<std::string_view, Value>, Count>& names, const std::string& name) {
        const auto found = std::ranges::find(names, name, &std::pair<std::string_view, Value>::first);
        if (found == names.end()) {
            throw std::runtime_error(std::format("The game data has the unknown word {}", name));
        }
        return found->second;
    }

    guide_rank rank_named(const std::string& name) {
        using enum guide_rank;
        return named(std::to_array<std::pair<std::string_view, guide_rank>>({{"first", first}, {"low", low}, {"high", high}, {"g", g}, {"treasure", treasure}, {"training", training}}), name);
    }

    quest_giver giver_named(const std::string& name) {
        using enum quest_giver;
        return named(std::to_array<std::pair<std::string_view, quest_giver>>({{"village", village}, {"nekoht", nekoht}, {"guild", guild}, {"event", event}, {"challenge", challenge}, {"treasure", treasure}, {"training", training}}), name);
    }

    reward_kind kind_named(const std::string& name) {
        using enum reward_kind;
        return named(std::to_array<std::pair<std::string_view, reward_kind>>({{"main", main}, {"extra", extra}, {"slain", slain}, {"hunted", hunted}, {"minutes", minutes}, {"points", points}}), name);
    }

    std::map<int, std::vector<chance_row>> chance_lists(const common::sqlite_database& database) {
        std::map<int, std::vector<chance_row>> out;
        common::sqlite_statement rows = database.prepare("SELECT LIST_ID, ITEM_ID, AMOUNT, CHANCE FROM CHANCE_LIST_ITEM ORDER BY LIST_ID, POSITION");
        while (rows.step()) {
            out[rows.column_int(0)].emplace_back(rows.column_int(1), rows.column_int(2), rows.column_int(3));
        }
        return out;
    }

    // the box has a stack for every hunter
    void add_supply(std::vector<supply_row>& box, const supply_row& stack) {
        const auto same = std::ranges::find(box, stack.get_item_id(), &supply_row::get_item_id);
        if (same == box.end()) {
            box.push_back(stack);
        }
        else {
            *same = supply_row(stack.get_item_id(), same->get_amount() + stack.get_amount());
        }
    }
}

user_data::reference_book user_data::reference_book::load(const std::filesystem::path& file) {
    common::sqlite_database database = common::sqlite_database::open_read_only(file);
    // everything of one moment, the fights of a monster may be written meanwhile
    database.execute("BEGIN");
    db::controller::require_current_schema(database);
    reference_book out;
    out.load_items(database);
    out.load_quests(database);
    out.add_quest_sources();
    return out;
}

void user_data::reference_book::load_items(const common::sqlite_database& database) {
    common::sqlite_statement items = database.prepare("SELECT ID, RARITY, CARRY, PRICE, SELL_PRICE FROM ITEM");
    while (items.step()) {
        facts.emplace(items.column_int(0), item_facts(items.column_int(1), items.column_int(2), items.column_int(3), items.column_int(4)));
    }
}

void user_data::reference_book::load_quests(const common::sqlite_database& database) {
    const std::map<int, std::vector<chance_row>> lists = chance_lists(database);
    std::map<int, std::vector<quest_reward>> rewards;
    common::sqlite_statement paid = database.prepare("SELECT QUEST_ID, KIND, CONDITION, LIST_ID FROM QUEST_REWARD ORDER BY QUEST_ID, POSITION");
    while (paid.step()) {
        rewards[paid.column_int(0)].emplace_back(kind_named(paid.column_text(1)), paid.column_is_null(2) ? 0 : paid.column_int(2), lists.at(paid.column_int(3)));
    }
    std::map<int, std::vector<supply_row>> supplies;
    common::sqlite_statement box = database.prepare("SELECT QUEST_ID, ITEM_ID, AMOUNT FROM QUEST_SUPPLY ORDER BY QUEST_ID, POSITION");
    while (box.step()) {
        add_supply(supplies[box.column_int(0)], supply_row(box.column_int(1), box.column_int(2)));
    }
    common::sqlite_statement rows = database.prepare("SELECT ID, GIVER, RANK, STARS, NAME, GOAL, CLIENT, DESCRIPTION, FEE, REWARD, PENALTY, FRAMES, REQUIREMENT FROM QUESTS");
    while (rows.step()) {
        const int id = rows.column_int(0);
        quests.emplace(id, quest_page(id, quest_sign(giver_named(rows.column_text(1)), rank_named(rows.column_text(2)), rows.column_int(3)),
                                      quest_texts(rows.column_text(4), rows.column_text(5), rows.column_text(6), rows.column_text(7)),
                                      quest_terms(rows.column_int(8), rows.column_int(9), rows.column_int(10), rows.column_int(11) / FRAMES_A_MINUTE, rows.column_is_null(12) ? "" : rows.column_text(12)),
                                      std::move(rewards[id]), std::move(supplies[id])));
    }
}

void user_data::reference_book::add_quest_sources() {
    for (const auto& [id, page] : quests) {
        const reference_subject from(reference_kind::quest, id);
        const guide_rank rank = page.get_sign().get_rank();
        for (std::size_t number = 0; number < page.get_rewards().size(); number++) {
            for (const chance_row& row : page.get_rewards().at(number).get_rows()) {
                sources[row.get_item_id()].emplace_back(source_way::reward, from, rank, row.get_amount(), row.get_chance(), static_cast<int>(number));
            }
        }
        for (const supply_row& supply : page.get_supplies()) {
            sources[supply.get_item_id()].emplace_back(source_way::supply, from, rank, supply.get_amount(), std::nullopt, 0);
        }
    }
    const auto place = [this](const material_source& one) {
        const quest_page& page = quests.at(one.get_from().get_id());
        return std::tuple(one.get_way(), page.get_sign().get_rank(), page.get_texts().get_name(), one.get_from().get_id(), one.get_detail());
    };
    for (std::vector<material_source>& all : sources | std::views::values) {
        std::ranges::stable_sort(all, {}, place);
    }
}

const user_data::quest_page& user_data::reference_book::quest(const int id) const {
    return quests.at(id);
}

const user_data::item_facts& user_data::reference_book::facts_of(const int item_id) const {
    return facts.at(item_id);
}

const std::vector<user_data::material_source>& user_data::reference_book::sources_of(const int item_id) const {
    static const std::vector<material_source> none;
    const auto found = sources.find(item_id);
    return found != sources.end() ? found->second : none;
}
