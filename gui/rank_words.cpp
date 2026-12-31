#include "rank_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::guide_rank;
    using user_data::quest_giver;
    using user_data::quest_section;
    using user_data::rank_filter;

    // stars above these are G1 to G3
    constexpr int LAST_STARS = 8;

    QString giver_name(const quest_giver giver) {
        switch (giver) {
            case quest_giver::village: return qtTrId("quest.village");
            case quest_giver::nekoht: return qtTrId("quest.nekoht");
            case quest_giver::guild: return qtTrId("quest.guild");
            case quest_giver::event: return qtTrId("quest.event");
            case quest_giver::challenge: return qtTrId("quest.challenge");
            case quest_giver::treasure: return qtTrId("rank.treasure");
            case quest_giver::training: return qtTrId("rank.training");
        }
        return {};
    }
}

QString rank_words::filter_name(const rank_filter filter) {
    switch (filter) {
        case rank_filter::all: return qtTrId("rank.all");
        case rank_filter::low: return qtTrId("rank.low");
        case rank_filter::high: return qtTrId("rank.high");
        case rank_filter::g: return qtTrId("rank.g");
        case rank_filter::treasure: return qtTrId("rank.treasure");
        case rank_filter::training: return qtTrId("rank.training");
    }
    return {};
}

QString rank_words::rank_name(const guide_rank rank) {
    switch (rank) {
        case guide_rank::first: return qtTrId("rank.first");
        case guide_rank::low: return qtTrId("rank.low");
        case guide_rank::high: return qtTrId("rank.high");
        case guide_rank::g: return qtTrId("rank.g");
        case guide_rank::treasure: return qtTrId("rank.treasure");
        case guide_rank::training: return qtTrId("rank.training");
    }
    return {};
}

QString rank_words::short_name(const guide_rank rank) {
    switch (rank) {
        case guide_rank::first: return qtTrId("rank.first-short");
        case guide_rank::low: return qtTrId("rank.low-short");
        case guide_rank::high: return qtTrId("rank.high-short");
        case guide_rank::g: return qtTrId("rank.g-short");
        case guide_rank::treasure: return qtTrId("rank.treasure-short");
        case guide_rank::training: return qtTrId("rank.training");
    }
    return {};
}

QString rank_words::section_name(const quest_section section) {
    switch (section) {
        case quest_section::village: return qtTrId("quest.village");
        case quest_section::nekoht: return qtTrId("quest.nekoht");
        case quest_section::guild_low: return qtTrId("quest.guild-low");
        case quest_section::guild_high: return qtTrId("quest.guild-high");
        case quest_section::guild_g: return qtTrId("quest.guild-g");
        case quest_section::event: return qtTrId("quest.event");
        case quest_section::challenge: return qtTrId("quest.challenge");
        case quest_section::treasure: return qtTrId("rank.treasure");
        case quest_section::training: return qtTrId("rank.training");
    }
    return {};
}

QString rank_words::type_name(const user_data::quest_type type) {
    using user_data::quest_type;
    switch (type) {
        case quest_type::slaying: return qtTrId("quest.slaying");
        case quest_type::gathering: return qtTrId("quest.gathering");
        case quest_type::hunting: return qtTrId("quest.hunting");
        case quest_type::special: return qtTrId("quest.special");
        case quest_type::treasure: return qtTrId("quest.treasure");
        case quest_type::epic: return qtTrId("quest.epic");
    }
    return {};
}

QString rank_words::short_type(const user_data::quest_type type) {
    using user_data::quest_type;
    switch (type) {
        case quest_type::slaying: return qtTrId("quest.slaying-short");
        case quest_type::gathering: return qtTrId("quest.gathering-short");
        case quest_type::hunting: return qtTrId("quest.hunting-short");
        case quest_type::special: return qtTrId("quest.special-short");
        case quest_type::treasure: return {};
        case quest_type::epic: return qtTrId("quest.epic-short");
    }
    return {};
}

QString rank_words::stars(const user_data::quest_sign& sign) {
    switch (sign.get_giver()) {
        case quest_giver::challenge:
        case quest_giver::treasure:
        case quest_giver::training: return {};
        case quest_giver::guild:
        case quest_giver::event:
            if (sign.get_stars() > LAST_STARS) {
                return u"G%1"_s.arg(sign.get_stars() - LAST_STARS);
            }
            break;
        case quest_giver::village:
        case quest_giver::nekoht: break;
    }
    return u"★%1"_s.arg(sign.get_stars());
}

QString rank_words::place(const user_data::quest_sign& sign) {
    const QString level = stars(sign);
    return level.isEmpty() ? giver_name(sign.get_giver()) : giver_name(sign.get_giver()) + u" "_s + level;
}
