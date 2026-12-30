#include "damage_words.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <utility>

#include <QStringList>

#include "damage/damage_parts.h"
#include "search_session/weapon_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    // the preposition goes only before a monster
    QString against(const QString& preposition, const user_data::target& monster) {
        if (monster.get_name().empty()) {
            return u", no monster chosen"_s;
        }
        const QString name = QString::fromStdString(monster.get_name());
        return u" %1 "_s.arg(preposition) + (monster.get_ranks().empty() ? name : u"%1 %2"_s.arg(QString::fromStdString(user_data::rank_name(monster.get_rank().get_rank())), name));
    }

    QString time_text(const double frames) {
        const int seconds = static_cast<int>(std::lround(frames / 30));
        return seconds % 60 == 0 ? u"%1 min"_s.arg(seconds / 60) : u"%1 min %2 s"_s.arg(seconds / 60).arg(seconds % 60);
    }

    QString about(const user_data::damage_result& result, const user_data::target& monster, const bool low_health) {
        const QString attacks = u"%1 of attacks"_s.arg(time_text(result.get_frames()));
        const QString health = low_health ? u" at 40% of your health"_s : QString();
        return monster.get_name().empty() ? attacks + health + against({}, monster) : attacks + against(u"on"_s, monster) + health;
    }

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

    // only what happened
    QStringList course_notes(const user_data::course_result& course) {
        using enum user_data::status_kind;
        QStringList out;
        for (const auto& [kind, what] : {std::pair(paralysis, u"Paralysed ×%1"_s), std::pair(stun, u"Stunned ×%1"_s), std::pair(sleep, u"Asleep ×%1"_s)}) {
            if (course.get_count(kind) > 0) {
                out << what.arg(course.get_count(kind));
            }
        }
        if (const int enraged = static_cast<int>(std::lround(course.get_enraged() * 100)); enraged > 0) {
            out << u"Enraged %1% of the time"_s.arg(enraged);
        }
        if (const int lost = static_cast<int>(std::lround(course.get_lost() * 100)); lost > 0) {
            out << u"Dodging or blocking %1% of the time"_s.arg(lost);
        }
        if (const int slain = static_cast<int>(course.get_monsters()); slain > 0) {
            out << u"Slain ×%1"_s.arg(slain);
        }
        return out;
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
            out << u"Songs played again ×%1"_s.arg(result.get_recitals());
        }
        else if (result.get_damage().get(user_data::damage_source::songs) > 0) {
            out << u"Songs played once"_s;
        }
        if (result.is_bouncing()) {
            out << u"Bounces off"_s;
        }
        if (result.get_course()) {
            out << course_notes(*result.get_course());
        }
        return out;
    }
}

QString damage_header(const user_data::target& monster) {
    return u"Damage per minute"_s + against(u"to"_s, monster);
}

QString chain_text(const std::vector<std::string>& moves) {
    return chain_text(std::span(moves));
}

// the part that takes the most
static QString part_of(const user_data::damage_result& result, const user_data::target& monster) {
    if (monster.get_parts().size() < 2) {
        return {};
    }
    const std::string name = monster.get_part_name(static_cast<std::size_t>(result.get_part()));
    return !name.empty() ? QString::fromStdString(name) : u"Part %1"_s.arg(result.get_part() + 1);
}

shown_damage damage_of(const user_data::damage_result& result, const user_data::target& monster, const bool low_health) {
    // a bow is never loaded
    const bool bowgun = result.get_reloads() > 0;
    return shown_damage(user_data::parts_of(result), about(result, monster, low_health), part_of(result, monster),
                        !result.get_moves().empty() ? chain_text(result.get_moves()) : bowgun ? QString() : shots_text(result.get_shots()), notes_of(result));
}

shown_damage damage_of(const user_data::weapon_damage& damage, const user_data::target& monster) {
    return damage_of(damage.get_with_skills(), monster, damage.is_at_low_health());
}

QString affinity_tip(const user_data::weapon_in_set& weapon) {
    const int more = weapon.affinity_from_sharpness();
    return more > 0 ? u"+%1% from Sharpness +1"_s.arg(more) : QString();
}
