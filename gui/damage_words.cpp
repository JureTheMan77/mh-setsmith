#include "damage_words.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>

#include <QStringList>

#include "damage/damage_parts.h"
#include "search_session/weapon_words.h"

using namespace Qt::Literals::StringLiterals;

QString damage_about(const user_data::target& monster, const bool low_health) {
    QString who = monster.get_name().empty() ? u"a target without resistances"_s : QString::fromStdString(monster.get_name());
    if (!monster.get_ranks().empty()) {
        who.prepend(QString::fromStdString(user_data::rank_name(monster.get_rank().get_rank())) + ' ');
    }
    return (low_health ? u"5 minutes of attacks on %1 at 40% of your health"_s : u"5 minutes of attacks on %1"_s).arg(who);
}

namespace {
    // the line may wrap only at the arrows
    QString unbroken(QString text) {
        return text.replace(' ', QChar(QChar::Nbsp));
    }

    QString times(const QString& what, const int count) {
        return count > 1 ? u"%1%2×%3"_s.arg(what, QString(QChar(QChar::Nbsp))).arg(count) : what;
    }

    QString chain_text(const std::span<const std::string> moves) {
        QStringList out;
        for (std::size_t at = 0; at < moves.size();) {
            const std::span<const std::string> rest = moves.subspan(at);
            // the repeat that leaves out the most
            std::size_t length = 1;
            std::size_t count = 1;
            for (std::size_t size = 1; size <= rest.size() / 2; size++) {
                std::size_t repeats = 1;
                while ((repeats + 1) * size <= rest.size() && std::ranges::equal(rest.first(size), rest.subspan(repeats * size, size))) {
                    repeats++;
                }
                if ((repeats - 1) * size > (count - 1) * length) {
                    length = size;
                    count = repeats;
                }
            }
            const QString what = length == 1 ? unbroken(QString::fromStdString(rest.front())) : u"(%1)"_s.arg(chain_text(rest.first(length)));
            out << times(what, static_cast<int>(count));
            at += length * count;
        }
        return out.join(u" → "_s);
    }

    // what a bow shoots, a bowgun tells it by the ammo
    QString shots_text(const std::vector<user_data::fired_shots>& shots) {
        QStringList out;
        for (const user_data::fired_shots& one : shots) {
            const int count = static_cast<int>(std::lround(one.get_count()));
            if (count > 0) {
                const QString charge = u"Charge %1"_s.arg(one.get_charge() + 1);
                const QString what = one.get_name().empty() ? charge : u"%1 with %2"_s.arg(charge, QString::fromStdString(one.get_name()));
                out << u"%1%2×%3"_s.arg(unbroken(what), QString(QChar(QChar::Nbsp))).arg(count);
            }
        }
        return out.join(u" → "_s);
    }

    QStringList notes_of(const user_data::damage_result& result) {
        QStringList out;
        if (result.get_sharpenings() > 0) {
            out << u"Sharpened ×%1"_s.arg(result.get_sharpenings());
        }
        if (result.get_reloads() > 0) {
            out << u"Reloaded ×%1"_s.arg(result.get_reloads());
        }
        if (result.get_recitals() > 0) {
            out << u"Songs repeated ×%1"_s.arg(result.get_recitals());
        }
        else if (result.get_damage().get(user_data::damage_source::songs) > 0) {
            out << u"Songs not repeated"_s;
        }
        if (result.is_bouncing()) {
            out << u"Bounces off"_s;
        }
        return out;
    }
}

QString chain_text(const std::vector<std::string>& moves) {
    return chain_text(std::span(moves));
}

shown_damage damage_of(const user_data::damage_result& result, const user_data::target& monster, const bool low_health) {
    // a bow is never loaded
    const bool bowgun = result.get_reloads() > 0;
    return shown_damage(user_data::parts_of(result), damage_about(monster, low_health), monster.get_parts().size() > 1 ? u"Part %1"_s.arg(result.get_part() + 1) : QString(),
                        !result.get_moves().empty() ? chain_text(result.get_moves()) : bowgun ? QString() : shots_text(result.get_shots()), notes_of(result));
}

shown_damage damage_of(const user_data::weapon_damage& damage, const user_data::target& monster) {
    return damage_of(damage.get_with_skills(), monster, damage.is_at_low_health());
}

QString affinity_tip(const user_data::weapon_in_set& weapon) {
    const int more = weapon.affinity_from_sharpness();
    return more > 0 ? u"+%1% from Sharpness +1"_s.arg(more) : QString();
}
