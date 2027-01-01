#include "source_words.h"

#include <QLocale>

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::reward_kind;
    using user_data::source_way;
}

QString source_words::way_name(const source_way way) {
    switch (way) {
        case source_way::reward: return qtTrId("source.rewards");
        case source_way::supply: return qtTrId("source.supplies");
        case source_way::carve: return qtTrId("source.carves");
        case source_way::capture: return qtTrId("source.captures");
        case source_way::broken_part: return qtTrId("source.broken-parts");
        case source_way::gather: return qtTrId("source.gathering");
        case source_way::mine: return qtTrId("source.mining");
        case source_way::bugs: return qtTrId("source.bugs");
        case source_way::shop: return qtTrId("source.shops");
        case source_way::offer: return qtTrId("source.offers");
        case source_way::points: return qtTrId("source.pokke-points");
        case source_way::trenya: return qtTrId("source.trenya");
        case source_way::farm: return qtTrId("source.farm");
        case source_way::veggie_trade: return qtTrId("source.veggie-trades");
        case source_way::veggie_gift: return qtTrId("source.veggie-gifts");
        case source_way::gift: return qtTrId("source.gifts");
    }
    return {};
}

QString source_words::reward_name(const user_data::quest_reward& reward) {
    const QString count = QLocale().toString(reward.get_condition());
    switch (reward.get_kind()) {
        case reward_kind::main: return qtTrId("quest.reward");
        case reward_kind::extra: return qtTrId("quest.extra-reward");
        case reward_kind::slain: return qtTrId("quest.slain-reward");
        case reward_kind::hunted: return qtTrId("quest.hunted-reward").arg(count);
        case reward_kind::minutes: return qtTrId("quest.minutes-reward").arg(count);
        case reward_kind::points: return qtTrId("quest.points-reward").arg(count);
    }
    return {};
}

QString source_words::reward_note(const user_data::quest_reward& reward) {
    const QString count = QLocale().toString(reward.get_condition());
    switch (reward.get_kind()) {
        case reward_kind::main: return {};
        case reward_kind::extra: return qtTrId("source.extra");
        case reward_kind::slain: return qtTrId("source.slain");
        case reward_kind::hunted: return qtTrId("source.hunted").arg(count);
        case reward_kind::minutes: return qtTrId("source.minutes").arg(count);
        case reward_kind::points: return qtTrId("source.points").arg(count);
    }
    return {};
}

QString source_words::amount(const int amount) {
    return u"×%1"_s.arg(amount);
}

QString source_words::chance(const int percent) {
    return u"%1%"_s.arg(percent);
}

int source_words::share(const user_data::quest_reward& reward, const user_data::chance_row& row) {
    return reward.is_sure(row) ? 100 : row.get_chance();
}

QString source_words::chance(const user_data::quest_reward& reward, const user_data::chance_row& row) {
    return reward.is_sure(row) ? qtTrId("source.sure") : chance(row.get_chance());
}
