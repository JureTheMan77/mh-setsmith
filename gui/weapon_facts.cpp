#include "weapon_facts.h"

#include <algorithm>
#include <ranges>
#include <utility>

#include <QFont>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>

#include "card_parts.h"
#include "damage_words.h"
#include "flow_layout.h"
#include "icons.h"
#include "notes_label.h"
#include "search_session/weapon_words.h"
#include "sharpness_bar.h"
#include "shown_gear.h"

using namespace Qt::Literals::StringLiterals;
using namespace card_parts;

namespace {
    // parts that stay together when the row wraps
    class part {
    private:
        QWidget* box;
        QHBoxLayout* line;

    public:
        explicit part(QWidget* row) : box(new QWidget(row)), line(new QHBoxLayout(box)) {
            line->setContentsMargins(0, 0, 0, 0);
            line->setSpacing(5);
            row->layout()->addWidget(box);
        }

        void add(QWidget* widget) const {
            line->addWidget(widget);
        }

        void name(const QString& text) const {
            add(muted_label(text, box));
        }

        QLabel* value(const char* object, const QString& text) const {
            QLabel* label = text_label(text, box);
            label->setObjectName(object);
            add(label);
            return label;
        }

        QLabel* muted_value(const char* object, const QString& text) const {
            QLabel* label = value(object, text);
            label->setProperty("muted", true);
            return label;
        }

        [[nodiscard]] QWidget* widget() const {
            return box;
        }
    };

    QWidget* new_row(QWidget* parent, const int spacing) {
        auto* row = new QWidget(parent);
        new flow_layout(spacing, row);
        return row;
    }

    void make_bold(QLabel* label) {
        QFont font = label->font();
        font.setBold(true);
        label->setFont(font);
    }

    void set_tone(QLabel* label, const int value, const int plain) {
        if (value != plain) {
            label->setProperty("tone", value > plain ? "good" : "bad");
        }
    }

    QWidget* attack_row(const int id, const user_data::weapon_in_set& weapon, const user_data::weapon_damage* done, const user_data::target& monster, const std::optional<int> stage,
                        const std::optional<shown_songs>& songs, const std::shared_ptr<const game_icons>& icons, QWidget* parent) {
        const user_data::weapon_values& plain = weapon.get_plain();
        const user_data::weapon_values& now = weapon.get_with_skills();
        QWidget* row = new_row(parent, 18);
        const part attack(row);
        QLabel* number = attack.value("weapon_attack", QString::number(now.get_attack()));
        make_bold(number);
        set_tone(number, now.get_attack(), plain.get_attack());
        if (const int more = now.get_attack() - plain.get_attack(); more != 0) {
            attack.muted_value("weapon_attack_change", u"(%1)"_s.arg(signed_number(more)));
        }
        if (stage) {
            attack.muted_value("weapon_mod", u"(%1)"_s.arg(qtTrId("stat.mod").arg(*stage + 1)));
        }
        if (monster.is_simulated()) {
            const part damage(row);
            damage.name(qtTrId("stat.simulated-dpm"));
            if (done == nullptr) {
                damage.muted_value("weapon_damage", u"…"_s);
            } else {
                const int total = done->get_with_skills().get_per_minute();
                const int without = done->get_plain().get_per_minute();
                set_tone(damage.value("weapon_damage", QString::number(total)), total, without);
                if (const int more = total - without; more != 0) {
                    damage.muted_value("weapon_damage_change", u"(%1)"_s.arg(signed_number(more)));
                }
                show_damage(damage.widget(), damage_of(*done, monster).of_weapon(id));
            }
        }
        if (songs) {
            const part notes(row);
            notes.name(qtTrId("stat.notes"));
            auto* label = new notes_label(songs->get_notes(), icons, notes.widget());
            label->setObjectName("weapon_notes");
            notes.add(label);
            show_songs(notes.widget(), *songs);
        }
        for (const auto& [value, before] : std::views::zip(now.get_attributes(), plain.get_attributes())) {
            const part one(row);
            one.name(user_data::is_status(value.get_kind()) ? qtTrId("stat.status") : qtTrId("stat.element"));
            QLabel* icon = icon_label(attribute_icon(value.get_kind(), *icons), QString::fromStdString(user_data::attribute_name(value.get_kind())), one.widget());
            icon->setObjectName("weapon_attribute_icon");
            one.add(icon);
            set_tone(one.value("weapon_attribute", QString::number(value.get_value())), value.get_value(), before.get_value());
            if (const int more = value.get_value() - before.get_value(); more != 0) {
                one.muted_value("weapon_attribute_change", u"(%1)"_s.arg(signed_number(more)));
            }
        }
        const part affinity(row);
        affinity.name(qtTrId("stat.affinity"));
        const int percent = now.get_affinity();
        set_tone(affinity.value("weapon_affinity", percent < 0 ? u"−%1%"_s.arg(-percent) : u"%1%"_s.arg(percent)), percent, plain.get_affinity());
        if (const int more = percent - plain.get_affinity(); more != 0) {
            affinity.muted_value("weapon_affinity_change", u"(%1%)"_s.arg(signed_number(more)));
        }
        affinity.widget()->setToolTip(affinity_tip(weapon));
        return row;
    }

    // the last shot of the chain is the one a bow is used for, the ones before it stay muted
    QWidget* shots_row(const std::vector<user_data::bow_shot>& shots, QWidget* parent) {
        QWidget* row = new_row(parent, 5);
        for (std::size_t index = 0; index < shots.size(); index++) {
            const user_data::bow_shot& shot = shots.at(index);
            const bool last = index + 1 == shots.size();
            const part one(row);
            const QString name = QString::fromStdString(user_data::shot_name(shot.get_kind()));
            QLabel* label = last ? one.value("weapon_shot", name) : one.muted_value("weapon_shot", name);
            if (last) {
                make_bold(label);
                if (shot.is_from_skill() || shot.get_bonus() > 0) {
                    label->setProperty("tone", "good");
                }
            }
            if (shot.get_bonus() > 0) {
                one.muted_value("weapon_shot_bonus", u"(+%1%)"_s.arg(shot.get_bonus()));
            }
            if (!last) {
                one.name("·");
            }
        }
        return row;
    }

    QWidget* handling_row(const user_data::weapon_values& now, const user_data::weapon_values& plain, QWidget* parent) {
        QWidget* row = new_row(parent, 18);
        const part reload(row);
        set_tone(reload.value("weapon_reload", QString::fromStdString(user_data::reload_name(*now.get_reload()))), *now.get_reload(), *plain.get_reload());
        const part recoil(row);
        recoil.name(qtTrId("stat.recoil"));
        set_tone(recoil.value("weapon_recoil", QString::fromStdString(user_data::recoil_name(*now.get_recoil()))), *now.get_recoil(), *plain.get_recoil());
        return row;
    }
}

weapon_facts::weapon_facts(std::shared_ptr<const game_icons> icons, QGridLayout* grid, const int first_row, QWidget* parent)
    : icons(or_none(std::move(icons))), grid(grid), first_row(first_row), parent(parent) {
}

void weapon_facts::add_row(const QString& name, QWidget* values) {
    const int row = first_row + static_cast<int>(cells.size() / 2);
    QLabel* label = muted_label(name, parent);
    grid->addWidget(label, row, 0);
    grid->addWidget(values, row, 1);
    cells.push_back(label);
    cells.push_back(values);
}

void weapon_facts::clear() {
    for (QWidget* cell : cells) {
        grid->removeWidget(cell);
        // gone at once for whoever looks for it by name
        cell->hide();
        cell->setParent(nullptr);
        cell->deleteLater();
    }
    cells.clear();
}

void weapon_facts::show(const int id, const user_data::weapon_in_set& weapon, const user_data::weapon_damage* damage, const user_data::target& monster, const std::optional<int> stage,
                        const std::optional<shown_songs>& songs) {
    clear();
    const user_data::weapon_values& now = weapon.get_with_skills();
    add_row(qtTrId("stat.attack"), attack_row(id, weapon, damage, monster, stage, songs, icons, parent));
    if (now.get_sharpness()) {
        auto* bar = new sharpness_bar(parent);
        bar->setObjectName("weapon_sharpness");
        bar->set_sharpness(*now.get_sharpness(), weapon.sharpness_change());
        add_row(qtTrId("stat.sharpness"), bar);
    } else if (!now.get_shots().empty()) {
        add_row(qtTrId("stat.shots"), shots_row(now.get_shots(), parent));
    } else if (now.get_reload() && now.get_recoil()) {
        add_row(qtTrId("stat.reload"), handling_row(now, weapon.get_plain(), parent));
    }
}
