#include "guide_tables.h"

#include <algorithm>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>

#include "common/string_tools.h"

namespace {
    using model::value;

    // every different list of chances once
    class chance_lists {
    private:
        std::map<game::chance_list, int> ids;
        model::table lists = {"CHANCE_LIST", {"ID"}, {}};
        model::table items = {"CHANCE_LIST_ITEM", {"LIST_ID", "POSITION", "ITEM_ID", "AMOUNT", "CHANCE"}, {}};

    public:
        [[nodiscard]] value id_of(const game::chance_list& list) {
            const auto [found, added] = ids.emplace(list, static_cast<int>(ids.size()) + 1);
            const value id = value::number(found->second);
            if (added) {
                lists.rows.push_back({id});
                long long position = 0;
                for (const game::chance_item& one : list) {
                    items.rows.push_back({id, value::number(position++), value::number(one.item_index), value::number(one.amount), value::number(one.chance)});
                }
            }
            return id;
        }

        void hand_over(std::vector<model::table>& out) {
            out.push_back(std::move(lists));
            out.push_back(std::move(items));
        }
    };

    std::string rank_name(const game::guide_rank rank) {
        switch (rank) {
            case game::guide_rank::first: return "first";
            case game::guide_rank::low: return "low";
            case game::guide_rank::high: return "high";
            case game::guide_rank::g: return "g";
            case game::guide_rank::treasure: return "treasure";
            case game::guide_rank::training: return "training";
        }
        throw std::logic_error("A rank without a name");
    }

    std::string giver_name(const game::quest_giver giver) {
        switch (giver) {
            case game::quest_giver::village: return "village";
            case game::quest_giver::nekoht: return "nekoht";
            case game::quest_giver::guild: return "guild";
            case game::quest_giver::event: return "event";
            case game::quest_giver::challenge: return "challenge";
            case game::quest_giver::treasure: return "treasure";
            case game::quest_giver::training: return "training";
        }
        throw std::logic_error("A giver of quests without a name");
    }

    std::string kind_name(const game::reward_kind kind) {
        switch (kind) {
            case game::reward_kind::main: return "main";
            case game::reward_kind::extra: return "extra";
            case game::reward_kind::slain: return "slain";
            case game::reward_kind::hunted: return "hunted";
            case game::reward_kind::minutes: return "minutes";
            case game::reward_kind::points: return "points";
        }
        throw std::logic_error("A kind of reward without a name");
    }

    std::string place_name(const game::carve_place place) {
        switch (place) {
            case game::carve_place::body: return "body";
            case game::carve_place::tail: return "tail";
            case game::carve_place::dropped: return "dropped";
        }
        throw std::logic_error("A place to carve without a name");
    }

    std::string status_name(const game::status kind) {
        switch (kind) {
            case game::status::paralysis: return "paralysis";
            case game::status::stun: return "stun";
            case game::status::sleep: return "sleep";
        }
        throw std::logic_error("A status without a name");
    }

    std::string gather_name(const game::gather_kind kind) {
        switch (kind) {
            case game::gather_kind::gather: return "gather";
            case game::gather_kind::mine: return "mine";
            case game::gather_kind::bugs: return "bugs";
        }
        throw std::logic_error("A kind of gathering without a name");
    }

    value x_of(const std::optional<game::picture_spot>& spot) {
        return spot ? value::real(spot->x) : value::null();
    }

    value y_of(const std::optional<game::picture_spot>& spot) {
        return spot ? value::real(spot->y) : value::null();
    }

    // the lists of the game repeat some quests
    std::map<int, const game::quest*> quests_by_id(const game::data& from_game) {
        std::map<int, const game::quest*> out;
        for (const std::vector<game::quest>* const list : {&from_game.quests, &from_game.event_quests}) {
            for (const game::quest& quest : *list) {
                const auto [found, added] = out.emplace(quest.id, &quest);
                if (!added && found->second->name != quest.name) {
                    throw std::runtime_error(std::format("The quest {} is called both {} and {}", quest.id, found->second->name, quest.name));
                }
                if (!util::string_tools::is_valid_utf8(quest.name)) {
                    throw std::runtime_error(std::format("The name of quest {} is not valid UTF-8", quest.id));
                }
            }
        }
        return out;
    }

    void add_quests(const game::data& from_game, chance_lists& lists, std::vector<model::table>& out) {
        model::table quests = {"QUESTS", {"ID", "NAME", "GIVER", "RANK", "STARS", "MAP_ID", "GOAL", "FAILURE", "DESCRIPTION", "CLIENT", "FEE", "REWARD", "PENALTY", "FRAMES", "REQUIREMENT"}, {}};
        model::table rewards = {"QUEST_REWARD", {"QUEST_ID", "POSITION", "KIND", "CONDITION", "LIST_ID"}, {}};
        model::table supplies = {"QUEST_SUPPLY", {"QUEST_ID", "POSITION", "ITEM_ID", "AMOUNT"}, {}};
        for (const auto& [number, quest] : quests_by_id(from_game)) {
            const value id = value::number(number);
            quests.rows.push_back({id, value::text(util::string_tools::trim(quest->name)), value::text(giver_name(quest->giver)), value::text(rank_name(quest->rank)), value::number(quest->stars),
                                   value::number(quest->map), value::text(quest->goal), value::text(quest->failure), value::text(quest->description), value::text(quest->client), value::number(quest->fee),
                                   value::number(quest->reward), value::number(quest->penalty), value::number(quest->frames), quest->requirement.empty() ? value::null() : value::text(quest->requirement)});
            long long position = 0;
            for (const game::quest_reward& reward : quest->rewards) {
                rewards.rows.push_back({id, value::number(position++), value::text(kind_name(reward.kind)), reward.condition == 0 ? value::null() : value::number(reward.condition), lists.id_of(reward.list)});
            }
            position = 0;
            for (const game::supply& supply : quest->supplies) {
                supplies.rows.push_back({id, value::number(position++), value::number(supply.item_index), value::number(supply.amount)});
            }
        }
        for (model::table* const one : {&quests, &rewards, &supplies}) {
            out.push_back(std::move(*one));
        }
    }

    void add_creatures(const game::data& from_game, std::vector<model::table>& out) {
        model::table creatures = {"CREATURE", {"ID", "NAME", "ICON", "LARGE"}, {}};
        model::table parts = {"CREATURE_PART", {"CREATURE_ID", "POSITION", "CUT", "IMPACT", "SHOT", "FIRE", "WATER", "ICE", "THUNDER", "DRAGON", "STUN"}, {}};
        model::table statuses = {"CREATURE_STATUS", {"CREATURE_ID", "STATUS", "THRESHOLD", "GROWTH", "DRAIN", "DRAIN_FRAMES"}, {}};
        for (const game::creature& one : from_game.creatures) {
            const value id = value::number(one.kind);
            creatures.rows.push_back({id, value::text(util::string_tools::trim(one.name)), value::number(one.icon), value::flag(one.large)});
            for (const auto& [number, part] : one.parts) {
                parts.rows.push_back({id, value::number(number), value::number(part.cut), value::number(part.impact), value::number(part.shot), value::number(part.fire), value::number(part.water), value::number(part.ice),
                                      value::number(part.thunder), value::number(part.dragon), value::number(part.stun)});
            }
            if (one.poison.threshold > 0) {
                statuses.rows.push_back({id, value::text("poison"), value::number(one.poison.threshold), value::number(one.poison.growth), value::number(one.poison.drain), value::number(one.poison.drain_frames)});
            }
            for (const game::monster_status& status : one.statuses) {
                statuses.rows.push_back({id, value::text(status_name(status.kind)), value::number(status.threshold), value::number(status.growth), value::number(status.drain), value::number(status.drain_frames)});
            }
        }
        model::table placed = {"QUEST_MONSTER", {"QUEST_ID", "POSITION", "CREATURE_ID", "AREA", "HEALTH", "PICTURE_X", "PICTURE_Y"}, {}};
        for (const auto& [number, quest] : quests_by_id(from_game)) {
            // the small ones stand in it once for every time
            std::set<std::tuple<int, int, double, double, int>> seen;
            for (const game::quest_creature& one : quest->creatures) {
                if (seen.emplace(one.kind, one.area, one.x, one.z, one.health).second) {
                    placed.rows.push_back({value::number(number), value::number(static_cast<long long>(seen.size()) - 1), value::number(one.kind), value::number(one.area), value::number(one.health), x_of(one.spot), y_of(one.spot)});
                }
            }
        }
        for (model::table* const one : {&creatures, &parts, &statuses, &placed}) {
            out.push_back(std::move(*one));
        }
    }

    void add_maps(const game::data& from_game, std::vector<model::table>& out) {
        model::table pictures = {"MAP_PICTURE", {"ID", "WIDTH", "HEIGHT", "PIXELS"}, {}};
        std::map<std::size_t, int> ids;
        for (const auto& [subfile, image] : from_game.map_pictures) {
            const int id = static_cast<int>(ids.size()) + 1;
            ids.emplace(subfile, id);
            pictures.rows.push_back({value::number(id), value::number(image.width), value::number(image.height), value::blob(image.pixels)});
        }
        model::table maps = {"MAP", {"ID", "NAME", "PICTURE_ID"}, {}};
        model::table areas = {"MAP_AREA", {"MAP_ID", "AREA", "LABEL"}, {}};
        for (const game::map_sheet& map : from_game.maps) {
            maps.rows.push_back({value::number(map.number), value::text(map.name), value::number(ids.at(map.picture))});
            for (std::size_t area = 0; map.charted && area < map.areas.size(); area++) {
                const std::optional<int> label = map.areas[area].label;
                areas.rows.push_back({value::number(map.number), value::number(static_cast<long long>(area)), label ? value::number(*label) : value::null()});
            }
        }
        for (model::table* const one : {&pictures, &maps, &areas}) {
            out.push_back(std::move(*one));
        }
    }

    // nothing where the point is not in the quest
    using gathered = std::optional<game::chance_list>;
    // the area, the kind and the place in the room
    using point_key = std::tuple<int, game::gather_kind, double, double>;

    point_key key_of(const game::quest_point& point) {
        return {point.area, point.kind, point.x, point.z};
    }

    gathered found_at(const game::quest& quest, const point_key& key) {
        for (const game::quest_point& point : quest.points) {
            if (key_of(point) == key) {
                return point.list;
            }
        }
        return std::nullopt;
    }

    // what most of the quests have
    gathered usual_of(const std::vector<const game::quest*>& quests, const point_key& key) {
        std::map<gathered, int> counts;
        for (const game::quest* quest : quests) {
            counts[found_at(*quest, key)]++;
        }
        return std::ranges::max_element(counts, {}, &std::pair<const gathered, int>::second)->first;
    }

    void add_points(const game::data& from_game, chance_lists& lists, std::vector<model::table>& out) {
        model::table points = {"GATHER_POINT", {"ID", "MAP_ID", "AREA", "KIND", "X", "Y"}, {}};
        model::table usual_lists = {"GATHER_LIST", {"POINT_ID", "RANK", "LIST_ID"}, {}};
        model::table others = {"QUEST_GATHER", {"QUEST_ID", "POINT_ID", "LIST_ID"}, {}};
        std::map<int, std::map<game::guide_rank, std::vector<const game::quest*>>> quests_of;
        std::map<int, std::map<point_key, std::optional<game::picture_spot>>> points_of;
        for (const auto& [number, quest] : quests_by_id(from_game)) {
            quests_of[quest->map][quest->rank].push_back(quest);
            for (const game::quest_point& point : quest->points) {
                points_of[quest->map].emplace(key_of(point), point.spot);
            }
        }
        long long id = 0;
        for (const auto& [map, known] : points_of) {
            for (const auto& [key, spot] : known) {
                points.rows.push_back({value::number(++id), value::number(map), value::number(std::get<int>(key)), value::text(gather_name(std::get<game::gather_kind>(key))), x_of(spot), y_of(spot)});
                for (const auto& [rank, quests] : quests_of.at(map)) {
                    const gathered usual = usual_of(quests, key);
                    if (usual) {
                        usual_lists.rows.push_back({value::number(id), value::text(rank_name(rank)), lists.id_of(*usual)});
                    }
                    for (const game::quest* quest : quests) {
                        if (const gathered here = found_at(*quest, key); here != usual) {
                            others.rows.push_back({value::number(quest->id), value::number(id), here ? lists.id_of(*here) : value::null()});
                        }
                    }
                }
            }
        }
        for (model::table* const one : {&points, &usual_lists, &others}) {
            out.push_back(std::move(*one));
        }
    }

    void add_materials(const game::data& from_game, chance_lists& lists, std::vector<model::table>& out) {
        model::table carves = {"CARVE", {"CREATURE_ID", "RANK", "PLACE", "TIMES", "LIST_ID"}, {}};
        for (const game::carve& one : from_game.carves) {
            carves.rows.push_back({value::number(one.kind), value::text(rank_name(one.rank)), value::text(place_name(one.place)), value::number(one.times), lists.id_of(one.list)});
        }
        model::table rewards = {"CREATURE_REWARD", {"CREATURE_ID", "RANK", "POSITION", "BREAK", "PART", "LIST_ID"}, {}};
        std::map<std::pair<int, game::guide_rank>, long long> positions;
        for (const game::creature_reward& one : from_game.creature_rewards) {
            const auto number = [](const std::optional<int>& what) { return what ? value::number(*what) : value::null(); };
            rewards.rows.push_back({value::number(one.kind), value::text(rank_name(one.rank)), value::number(positions[{one.kind, one.rank}]++), number(one.broken), number(one.part), lists.id_of(one.list)});
        }
        out.push_back(std::move(carves));
        out.push_back(std::move(rewards));
    }
}

std::vector<model::table> model::guide_tables(const game::data& from_game) {
    chance_lists lists;
    std::vector<table> rest;
    add_maps(from_game, rest);
    add_quests(from_game, lists, rest);
    add_creatures(from_game, rest);
    add_materials(from_game, lists, rest);
    add_points(from_game, lists, rest);
    std::vector<table> out;
    lists.hand_over(out);
    for (table& one : rest) {
        out.push_back(std::move(one));
    }
    return out;
}
