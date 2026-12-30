#include "gear_stats.h"

#include <algorithm>
#include <utility>

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

#include "card_colours.h"
#include "card_parts.h"
#include "game_icons.h"
#include "icons.h"
#include "named_item.h"
#include "notes_label.h"
#include "search_session/ammo_clips.h"
#include "search_session/weapon_in_set.h"
#include "search_session/weapon_words.h"
#include "sharpness_bar.h"
#include "sharpness_drawing.h"
#include "slot_row.h"
#include "song_words.h"
#include "tinted_label.h"
#include "tip_window.h"
#include "user_data/weapon_paths.h"
#include "way_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::gear_kind;

    // a skill the game gives no points
    constexpr auto TORSO_INC = "Torso Inc";
    constexpr int COATINGS_IN_LINE = 3;

    QString percent(const int value) {
        return value < 0 ? u"−%1%"_s.arg(-value) : u"%1%"_s.arg(value);
    }

    QString negative(const int value) {
        return value < 0 ? card_parts::signed_number(value) : QString::number(value);
    }

    // nothing for a piece everyone wears
    QString wearers(const data_structures::armor_piece_record& record) {
        QStringList out;
        if (record.is_blademaster() != record.is_gunner()) {
            out << (record.is_blademaster() ? qtTrId("hunter.blademaster") : qtTrId("hunter.gunner"));
        }
        if (record.is_male() != record.is_female()) {
            out << (record.is_male() ? qtTrId("hunter.male") : qtTrId("hunter.female"));
        }
        return out.join(u", "_s);
    }
}

gear_stats::gear_stats(const user_data::loaded_game& game, std::shared_ptr<const game_icons> icons_arg, const user_data::gear_ref& gear, QWidget* parent)
    : QWidget(parent), icons(std::move(icons_arg)), grid(new QGridLayout(this)) {
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(3);
    grid->setColumnStretch(0, 1);
    switch (gear.get_kind()) {
        case gear_kind::weapon:
            add_weapon(game, gear.get_id());
            break;
        case gear_kind::piece:
            add_piece(game, gear.get_id());
            break;
        case gear_kind::decoration: {
            const data_structures::decoration& decoration = game.get_decoration_lookup().at(gear.get_id());
            add_slots(decoration.get_slot_size());
            add_skills(game, decoration.get_skills_with_points());
            break;
        }
    }
}

void gear_stats::add(const QString& name, const QString& value) {
    QLabel* label = card_parts::text_label(value, this);
    label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    add(name, label, value);
}

void gear_stats::add(const QString& name, QWidget* value, const QString& text) {
    add(new tinted_label(name, muted_colour, this), name, value, text);
}

void gear_stats::add(QWidget* drawn_name, const QString& name, QWidget* value, const QString& text) {
    const int row = grid->rowCount();
    grid->addWidget(drawn_name, row, 0, Qt::AlignLeft | (text.contains('\n') ? Qt::AlignTop : Qt::AlignVCenter));
    grid->addWidget(value, row, 1, Qt::AlignRight | Qt::AlignVCenter);
    lines << u"%1 | %2"_s.arg(name, text);
}

void gear_stats::add_attribute(const user_data::weapon_attribute kind, const int value) {
    auto* both = new QWidget(this);
    auto* row = new QHBoxLayout(both);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(5);
    const QString name = QString::fromStdString(user_data::attribute_name(kind));
    row->addWidget(card_parts::icon_label(attribute_icon(kind, *icons), QString(), both));
    row->addWidget(card_parts::text_label(negative(value), both));
    add(name, both, negative(value));
}

void gear_stats::add_slots(const int count) {
    if (count == 0) {
        add(qtTrId("stat.slots"), u"–"_s);
        return;
    }
    auto* row = new slot_row(count, {}, icons, this);
    row->setFixedWidth(row->width() * count / 3);
    add(qtTrId("stat.slots"), row, QString::number(count));
}

void gear_stats::add_skills(const user_data::loaded_game& game, const std::map<int, int>& points) {
    if (points.empty()) {
        return;
    }
    grid->addWidget(tip_window::rule(this), grid->rowCount(), 0, 1, 2);
    for (const auto& [skill, value] : points) {
        const std::string& name = game.get_data().get_skills().at(skill).get_name();
        add(QString::fromStdString(name), name == TORSO_INC ? QString() : card_parts::signed_number(value));
    }
}

void gear_stats::add_songs(const user_data::loaded_game& game, const int id) {
    const std::optional<shown_songs> songs = songs_of(game, id);
    if (!songs) {
        return;
    }
    add(qtTrId("stat.notes"), new notes_label(songs->get_notes(), icons, this), QString::number(songs->get_notes().size()));
    for (const shown_song& song : songs->get_songs()) {
        QStringList notes;
        std::ranges::transform(song.get_notes(), std::back_inserter(notes), [](const QColor& note) { return note.name(); });
        add(song.get_name(), new notes_label(song.get_notes(), icons, this), notes.join(' '));
    }
}

void gear_stats::add_coatings(const user_data::loaded_game& game, const user_data::bow_coatings& coatings) {
    auto* all = new QWidget(this);
    auto* places = new QGridLayout(all);
    places->setContentsMargins(0, 0, 0, 0);
    places->setHorizontalSpacing(10);
    places->setVerticalSpacing(3);
    QString text;
    int told = 0;
    for (const user_data::coating_kind kind : coatings.get_kinds()) {
        const QString name = QString::fromStdString(user_data::coating_name(kind));
        places->addWidget(new named_item(game, icons, user_data::coating_item(kind), card_parts::text_label(name, all), all), told / COATINGS_IN_LINE, told % COATINGS_IN_LINE, Qt::AlignLeft);
        text += told == 0 ? QString() : told % COATINGS_IN_LINE == 0 ? u",\n"_s : u", "_s;
        text += name;
        told++;
    }
    if (told > 0) {
        add(qtTrId("stat.coatings"), all, text);
    }
    else {
        delete all;
    }
}

void gear_stats::add_ammo(const user_data::loaded_game& game, const user_data::bowgun_stats& bowgun) {
    auto* all = new QWidget(this);
    auto* column = new QVBoxLayout(all);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(3);
    QStringList rapid;
    for (const user_data::loaded_ammo& ammo : bowgun.get_ammo()) {
        if (ammo.get_rapid()) {
            const std::string& name = game.get_moves().get_shots().ammo_of(ammo.get_ammo_id()).get_name();
            rapid << QString::fromStdString(name);
            column->addWidget(new named_item(game, icons, name, card_parts::text_label(rapid.back(), all), all), 0, Qt::AlignLeft);
        }
    }
    if (!rapid.isEmpty()) {
        add(qtTrId("stat.rapid-fire"), all, rapid.join('\n'));
    }
    else {
        delete all;
    }
    for (const user_data::ammo_clips& ammo : user_data::ammo_clips_of(bowgun, game.get_moves().get_shots())) {
        QStringList clips;
        std::ranges::transform(ammo.get_clips(), std::back_inserter(clips), [](const int clip) { return clip > 0 ? QString::number(clip) : u"–"_s; });
        const QString name = QString::fromStdString(ammo.get_name());
        const QString text = clips.join(u" / "_s);
        // the levels of an ammo look the same
        const std::string item = game.find_item(ammo.get_name()) ? ammo.get_name() : ammo.get_name() + " Lv1";
        add(new named_item(game, icons, item, new tinted_label(name, muted_colour, this), this), name, card_parts::text_label(text, this), text);
    }
}

void gear_stats::add_weapon(const user_data::loaded_game& game, const int id) {
    const user_data::weapon_stats& stats = game.weapon_stats_of(id);
    const user_data::weapon_in_set worn = user_data::weapon_with_skills(stats, {}, {});
    const user_data::weapon_values& values = worn.get_plain();
    add(qtTrId("stat.attack"), QString::number(values.get_attack()));
    for (const user_data::attribute_value& one : values.get_attributes()) {
        add_attribute(one.get_kind(), one.get_value());
    }
    add(qtTrId("stat.affinity"), percent(values.get_affinity()));
    if (values.get_defence() != 0) {
        add(qtTrId("stat.defence"), card_parts::signed_number(values.get_defence()));
    }
    if (values.get_sharpness()) {
        auto* bar = new sharpness_bar(this);
        // nothing changes it, so it has no frame to make room for
        bar->setFixedSize(sharpness_bar_size());
        bar->set_sharpness(*values.get_sharpness(), 0);
        QStringList lengths;
        std::ranges::transform(*values.get_sharpness(), std::back_inserter(lengths), [](const int length) { return QString::number(length); });
        add(qtTrId("stat.sharpness"), bar, lengths.join(' '));
    }
    add_songs(game, id);
    if (const std::optional<user_data::weapon_shells>& shells = stats.get_shells()) {
        add(qtTrId("stat.shelling"), QString::fromStdString(user_data::shelling_name(shells->get_kind(), shells->get_level())));
    }
    int charge = 0;
    for (const user_data::bow_shot& shot : stats.get_shots()) {
        charge++;
        if (!shot.is_from_skill()) {
            add(qtTrId("damage.charge").arg(charge), QString::fromStdString(user_data::shot_name(shot.get_kind())));
        }
    }
    add_coatings(game, stats.get_coatings());
    if (const std::optional<user_data::bowgun_stats>& bowgun = stats.get_bowgun()) {
        add(qtTrId("stat.reload"), QString::fromStdString(user_data::reload_name(*values.get_reload())));
        add(qtTrId("stat.recoil"), QString::fromStdString(user_data::recoil_name(*values.get_recoil())));
        add_ammo(game, *bowgun);
    }
    add_slots(user_data::weapon_by_id(game.get_weapons(), id).get_decoration_slots());
    add(qtTrId("stat.rarity"), QString::number(game.weapon_rarity_of(id)));
}

void gear_stats::add_piece(const user_data::loaded_game& game, const int id) {
    const auto& records = game.get_data().get_armor_pieces();
    const auto record = std::ranges::find_if(records, [id](const data_structures::armor_piece_record& one) { return one.get_piece()->get_id() == id; });
    const data_structures::armor_piece& piece = *record->get_piece();
    add(qtTrId("stat.defence"), QString::number(piece.get_defence()));
    // the levels are the same for both sexes
    const data_structures::armor_costs& costs = game.get_armor_costs(false);
    const int usual = costs.upgrade_of(id, 0, false).get_max_defence();
    const int highest = costs.upgrade_of(id, 0, true).get_max_defence();
    if (usual > piece.get_defence()) {
        add(qtTrId("stat.fully-upgraded"), QString::number(usual));
    }
    if (highest > usual) {
        add(way_words::after_last_quest(game), QString::number(highest));
    }
    using enum user_data::weapon_attribute;
    add_attribute(fire, piece.get_fire_resistance());
    add_attribute(water, piece.get_water_resistance());
    add_attribute(thunder, piece.get_thunder_resistance());
    add_attribute(ice, piece.get_ice_resistance());
    add_attribute(dragon, piece.get_dragon_resistance());
    add_slots(piece.get_decoration_slots());
    add(qtTrId("stat.rarity"), QString::number(record->get_rarity()));
    if (const QString only = wearers(*record); !only.isEmpty()) {
        add(qtTrId("stat.only-for"), only);
    }
    add_skills(game, piece.get_skills_with_points());
}
