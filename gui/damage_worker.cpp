#include "damage_worker.h"

#include <optional>

#include <QtConcurrent/QtConcurrentMap>

damage_worker::damage_worker(std::shared_ptr<const user_data::loaded_game> game, std::set<int> thresholds, const std::optional<user_data::worn_defence>& armor, QObject* parent)
    : QObject(parent), game(std::move(game)), thresholds(std::move(thresholds)), armor(armor) {
}

void damage_worker::start(std::vector<job> weapons, const user_data::hunted_monster& monster) {
    const int number = ++latest;
    background.start(
        this, std::make_unique<stop_flag>(),
        [game = game, thresholds = thresholds, armor = armor, weapons = std::move(weapons), monster](const stop_flag& flag) {
            const user_data::target against = game->target_of(monster);
            std::vector<std::optional<user_data::weapon_damage>> counted(weapons.size());
            std::vector<std::pair<const job*, std::optional<user_data::weapon_damage>*>> places;
            for (std::size_t at = 0; at < weapons.size(); at++) {
                places.emplace_back(&weapons.at(at), &counted.at(at));
            }
            QtConcurrent::blockingMap(places, [&](const auto& place) {
                if (!flag.is_stopped()) {
                    const auto& [id, state] = *place.first;
                    const auto whole = armor.transform([beside = game->defence_beside_armor(id)](const user_data::worn_defence& worn) { return user_data::worn_defence(worn.plain + beside, worn.with_skills + beside); });
                    *place.second = user_data::damage_with_skills(game->weapon_stats_of(id), thresholds, state, against, game->get_moves(), monster.uses_close_coating(), whole);
                }
            });
            results out;
            for (std::optional<user_data::weapon_damage>& one : counted) {
                if (one) {
                    out.push_back(std::move(*one));
                }
            }
            return out;
        },
        [this, number](const std::shared_ptr<const results>& damage) {
            if (number == latest) {
                Q_EMIT counted(damage);
            }
        });
}

void damage_worker::stop() {
    latest++;
    background.stop();
}
