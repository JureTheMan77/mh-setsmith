#include "owned_page.h"

#include <algorithm>
#include <limits>
#include <map>
#include <utility>

#include <QIcon>
#include <QComboBox>
#include <QDateTime>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QShowEvent>
#include <QTabWidget>
#include <QVBoxLayout>

#include "app_files.h"
#include "card_colours.h"
#include "common/sqlite_error.h"
#include "common/string_tools.h"
#include "notice_bar.h"
#include "notices/text_of.h"
#include "money_label.h"
#include "owned_item.h"
#include "owned_list_view.h"
#include "owned_model.h"
#include "owned_state.h"
#include "rarity_colors.h"
#include "tinted_label.h"
#include "save_game/owned_from_save.h"
#include "save_game/save_unlock.h"
#include "search_logic/search_rules.h"
#include "user_data/newer_file_error.h"
#include "user_data/owned_records.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    constexpr long NO_GAME_INDEX = std::numeric_limits<int>::max();
    constexpr long PIECE_TYPES = 5;
    constexpr long RANGED_AFTER = 1000000;

    using user_data::gear_kind;
    using user_data::gear_ref;

    owned_item item_of(const owned_kind kind, const shown_thing& thing, const std::string& name, const long order, const int recipes, const int number,
                       const QColor& colour, const int highest_level = 0, const std::optional<data_structures::weapon_class> weapon_class = std::nullopt) {
        return {kind, name, util::string_tools::fold_case(name), order, recipes, number, colour, highest_level, weapon_class, thing};
    }
}

owned_page::owned_page(owned_state* shared, QWidget* parent) : QWidget(parent), state(shared != nullptr ? shared : new owned_state(this)) {
    auto* layout = new QVBoxLayout(this);
    auto* top = new QHBoxLayout();
    top->addWidget(new QLabel(qtTrId("owned.save-file"), this));
    save_path = new QLineEdit(this);
    save_path->setObjectName("save_path");
    save_path->setReadOnly(true);
    save_path->setPlaceholderText("MHP2NDG.BIN");
    top->addWidget(save_path, 1);
    choose_save_file = new QPushButton(qtTrId("owned.choose"), this);
    choose_save_file->setObjectName("choose_save_file");
    top->addWidget(choose_save_file);
    hunter = new QComboBox(this);
    hunter->setObjectName("hunter");
    hunter->setMinimumContentsLength(10);
    top->addWidget(hunter);
    read_button = new QPushButton(qtTrId("owned.read-save"), this);
    read_button->setObjectName("read_save");
    read_button->setIcon(QIcon::fromTheme("document-open"));
    top->addWidget(read_button);
    read_at = new tinted_label(muted_colour, this);
    read_at->setObjectName("read_at");
    top->addWidget(read_at);
    layout->addLayout(top);
    auto* hunter_row = new QHBoxLayout();
    hunter_row->addWidget(new tinted_label(qtTrId("hunter.money"), muted_colour, this));
    money = new money_label(1.5, this);
    money->setObjectName("owned_money");
    hunter_row->addWidget(money);
    hunter_row->addSpacing(24);
    sex_caption = new tinted_label(qtTrId("hunter.sex"), muted_colour, this);
    hunter_row->addWidget(sex_caption);
    sex_value = new QLabel(this);
    sex_value->setObjectName("owned_sex");
    hunter_row->addWidget(sex_value);
    hunter_row->addStretch(1);
    layout->addLayout(hunter_row);
    error = new notice_bar(this);
    error->setObjectName("owned_notice");
    layout->addWidget(error);
    kinds = new QTabWidget(this);
    kinds->setObjectName("owned_kinds");
    for (const owned_kind kind : {owned_kind::material, owned_kind::decoration, owned_kind::armor, owned_kind::weapon}) {
        auto* list = new owned_list_view(kind, kinds);
        lists.at(static_cast<std::size_t>(kind)) = list;
        kinds->addTab(list, QString());
        connect(list->model(), &owned_model::edited, this, [this](const owned_item& item) { write({item}); });
        connect(list->model(), &owned_model::added, this, &owned_page::write);
    }
    // away from Read Save, in the corner like the Reset of Leave Out
    auto* reset_button = new QPushButton(qtTrId("common.reset"), kinds);
    reset_button->setObjectName("owned_reset");
    reset_button->setIcon(QIcon::fromTheme("edit-clear"));
    kinds->setCornerWidget(reset_button, Qt::TopRightCorner);
    layout->addWidget(kinds, 1);

    connect(choose_save_file, &QPushButton::clicked, this, [this] {
        const QString start = save_path->text().isEmpty() ? QString() : QFileInfo(save_path->text()).absolutePath();
        const QString chosen = QFileDialog::getOpenFileName(this, qtTrId("owned.choose-title"), start, u"%1 (*.BIN);;%2 (*)"_s.arg(qtTrId("owned.save-files"), qtTrId("owned.all-files")));
        if (!chosen.isEmpty()) {
            choose_save(chosen);
        }
    });
    connect(read_button, &QPushButton::clicked, this, &owned_page::read_save);
    // written at once like the counts, the lists stay as they are
    connect(money, &money_label::money_changed, this, [this](const int amount) {
        show_error(std::nullopt);
        writing = true;
        const bool written = state->set_money(amount);
        writing = false;
        if (written) {
            money->set_money(state->get().get_money());
        }
    });
    connect(reset_button, &QPushButton::clicked, this, &owned_page::reset);
    connect(hunter, &QComboBox::activated, this, &owned_page::remember_save);
    connect(state, &owned_state::changed, this, [this] {
        if (!writing && game != nullptr) {
            fill(state->get());
        }
        // any change of the list forgets the last Undo, a reading or reset sets its own after the write
        forget_undo();
    });
    connect(error, &notice_bar::action_clicked, this, [this] {
        if (shown_action == notice_action::undo) {
            undo();
        }
        else if (shown_action == notice_action::read_again) {
            read_save();
        }
    });
    connect(error, &notice_bar::closed, this, [this] {
        if (shown_action == notice_action::read_again) {
            closed_file_time = QFileInfo(save_path->text()).lastModified();
        }
        shown_action = notice_action::none;
        before.reset();
    });
    connect(state, &owned_state::failed, this, [this](const notices::notice_text& text) { show_error(text); });
    setEnabled(false);
    show_counts();
}

void owned_page::set_game(std::shared_ptr<const user_data::loaded_game> new_game, std::shared_ptr<const game_icons> new_icons) {
    if (new_game == game) {
        return;
    }
    game = std::move(new_game);
    icons = std::move(new_icons);
    setEnabled(game != nullptr);
    hunter->clear();
    if (game == nullptr) {
        fill(user_data::owned_list({}, {}, {}, {}));
        return;
    }
    fill(state->get());
    hunters_waiting = !save_path->text().isEmpty();
    if (isVisible()) {
        showEvent(nullptr);
    }
}

void owned_page::showEvent(QShowEvent* event) {
    if (event != nullptr) {
        QWidget::showEvent(event);
    }
    if (hunters_waiting && game != nullptr) {
        hunters_waiting = false;
        show_hunters(save_path->text(), stored_hunter());
    }
    check_save();
}

void owned_page::set_store_file(std::filesystem::path file) {
    store_file = std::move(file);
    try {
        const std::optional<user_data::save_source> source = user_data::owned_records::open(*store_file).load_save_source();
        if (source.has_value()) {
            save_path->setText(QString::fromStdString(source->get_path()));
            show_read_at(source->get_read_at());
        }
    }
    catch (const std::exception& failure) {
        show_error(notices::text_of(failure, notices::notice_subject::saved_data));
    }
    state->set_file(store_file);
}

void owned_page::set_form_sex(const search_logic::hunter_sex sex) {
    if (sex == form_sex) {
        return;
    }
    form_sex = sex;
    if (game != nullptr && !state->get().get_sex().has_value()) {
        fill(state->get());
    }
}

int owned_page::stored_hunter() const {
    if (!store_file.has_value()) {
        return 0;
    }
    try {
        const std::optional<user_data::save_source> source = user_data::owned_records::open(*store_file).load_save_source();
        return source.has_value() ? source->get_hunter() : 0;
    }
    catch (const common::sqlite_error&) {
        return 0;
    }
    catch (const user_data::newer_file_error&) {
        return 0;
    }
}

void owned_page::choose_save(const QString& path) {
    // the last reading was of another save
    if (path != save_path->text()) {
        show_read_at("");
    }
    save_path->setText(path);
    hunters_waiting = false;
    show_error(std::nullopt);
    show_hunters(path, stored_hunter());
    remember_save();
}

void owned_page::show_hunters(const QString& path, const int slot) {
    hunter->clear();
    if (game == nullptr) {
        return;
    }
    try {
        put_hunters(save_game::hunters_of(save_game::unlock(save_game::read_file(to_path(path)), game->get_save_cipher())), slot);
    }
    catch (const std::exception& failure) {
        show_error(notices::text_of(failure, notices::notice_subject::save_file));
    }
}

void owned_page::put_hunters(const std::vector<save_game::hunter_block>& hunters, const int slot) {
    hunter->clear();
    for (const save_game::hunter_block& block : hunters) {
        if (!block.get_name().empty()) {
            hunter->addItem(QString::fromStdString(block.get_name()), block.get_slot());
        }
    }
    hunter->setCurrentIndex(std::max(0, hunter->findData(slot)));
}

void owned_page::remember_save() {
    if (!store_file.has_value() || save_path->text().isEmpty()) {
        return;
    }
    // a save whose hunters cannot be read is remembered too, with the hunter of the last one
    const int slot = hunter->currentData().isValid() ? hunter->currentData().toInt() : stored_hunter();
    try {
        user_data::owned_records::open(*store_file).set_save_path(save_path->text().toStdString(), slot);
    }
    catch (const std::exception& failure) {
        // the path is written to the user's file
        show_error(notices::text_of(failure, notices::notice_subject::saved_data, notices::file_use::write));
    }
}

void owned_page::read_save() {
    if (game == nullptr) {
        return;
    }
    const QString path = save_path->text();
    try {
        const std::vector<save_game::hunter_block> hunters = save_game::hunters_of(save_game::unlock(save_game::read_file(to_path(path)), game->get_save_cipher()));
        const int wanted = hunter->currentData().isValid() ? hunter->currentData().toInt() : stored_hunter();
        auto block = std::ranges::find_if(hunters, [wanted](const save_game::hunter_block& found) { return found.get_slot() == wanted && !found.get_name().empty(); });
        if (block == hunters.end()) {
            block = std::ranges::find_if(hunters, [](const save_game::hunter_block& found) { return !found.get_name().empty(); });
        }
        if (block == hunters.end()) {
            show_error(notices::just(qtTrId("owned.no-hunter")));
            return;
        }
        const user_data::owned_list owned = save_game::owned_from(*block, *game);
        const std::string now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
        // cleared before the list is written, so that an error of the user file stays in view
        show_error(std::nullopt);
        if (store_file.has_value()) {
            undo_point point{state->get(), std::nullopt, path, hunter_items()};
            const bool written = state->write([&](user_data::owned_records& store) {
                point.source = store.load_save_source();
                store.replace_owned(user_data::save_source(path.toStdString(), block->get_slot(), block->get_name(), now), owned);
            });
            if (!written) {
                return;
            }
            before = std::move(point);
            error->show_notice(notice_kind::info, notices::just(qtTrId("owned.read-successful")), qtTrId("common.undo"));
            shown_action = notice_action::undo;
        }
        else {
            fill(owned);
        }
        put_hunters(hunters, block->get_slot());
        show_read_at(now);
        read_file_time = QFileInfo(path).lastModified();
        closed_file_time.reset();
    }
    catch (const std::exception& failure) {
        show_error(notices::text_of(failure, notices::notice_subject::save_file));
    }
}

void owned_page::fill(const user_data::owned_list& owned) {
    std::vector<owned_item> materials;
    std::vector<owned_item> decorations;
    std::vector<owned_item> armor;
    std::vector<owned_item> weapons;
    if (game != nullptr) {
        std::map<std::string, int> counts;
        for (const user_data::owned_material& material : owned.get_materials()) {
            counts.emplace(material.get_name(), material.get_count());
        }
        for (const user_data::material_entry& material : game->get_materials()) {
            owned_item& item = materials.emplace_back(item_of(owned_kind::material, material.get_item_id(), material.get_name(), material.get_item_id(),
                                                              material.get_recipe_count(), material.get_icon(), QColor::fromRgb(static_cast<QRgb>(material.get_colour()))));
            item.set_count(counts.contains(material.get_name()) ? counts.at(material.get_name()) : 0);
        }
        std::map<std::string, std::pair<int, int>> jewels;
        for (const user_data::owned_decoration& decoration : owned.get_decorations()) {
            jewels.emplace(decoration.get_name(), std::make_pair(decoration.get_in_box(), decoration.get_attached()));
        }
        for (const data_structures::decoration& decoration : game->get_data().get_decorations()) {
            const QColor colour = QColor::fromRgb(static_cast<QRgb>(game->decoration_colour_of(decoration.get_id()).value_or(0xFFFFFF)));
            owned_item& item = decorations.emplace_back(item_of(owned_kind::decoration, gear_ref(gear_kind::decoration, decoration.get_id()), decoration.get_name(),
                                                                decoration.get_id(), 0, 0, colour));
            if (const auto found = jewels.find(decoration.get_name()); found != jewels.end()) {
                item.set_count(found->second.first);
                item.set_attached(found->second.second);
            }
        }
        std::map<std::pair<int, std::string>, int> levels;
        for (const user_data::owned_armor& piece : owned.get_armor()) {
            levels.emplace(std::make_pair(piece.get_type(), piece.get_name()), piece.get_level());
        }
        const search_logic::hunter_sex sex = owned.get_sex().value_or(form_sex);
        for (const data_structures::armor_piece_record& record : game->get_data().get_armor_pieces()) {
            const data_structures::armor_piece& piece = *record.get_piece();
            const int type = std::to_underlying(piece.get_type()) + 1;
            // a piece of the other sex only while the hunter has it
            if (!search_logic::fits_sex(record, sex) && !levels.contains({type, piece.get_name()})) {
                continue;
            }
            const long order = game->piece_game_index(piece.get_id()).value_or(NO_GAME_INDEX) * PIECE_TYPES + type - 1;
            owned_item& item = armor.emplace_back(item_of(owned_kind::armor, gear_ref(gear_kind::piece, piece.get_id()), piece.get_name(), order, 0, type,
                                                          rarity_color(record.get_rarity()), game->highest_level_of(piece.get_id())));
            if (const auto found = levels.find({type, piece.get_name()}); found != levels.end()) {
                item.set_owned(true);
                item.set_level(std::min(found->second, item.get_highest_level()));
            }
        }
        std::map<std::pair<bool, std::string>, std::optional<data_structures::bowgun_state>> arms;
        for (const user_data::owned_weapon& weapon : owned.get_weapons()) {
            arms.emplace(std::make_pair(weapon.is_ranged(), weapon.get_name()), weapon.get_bowgun());
        }
        for (const data_structures::weapon& weapon : game->get_weapons().get_weapons()) {
            const long order = (weapon.is_ranged() ? RANGED_AFTER : 0) + game->weapon_game_index(weapon.get_id()).value_or(NO_GAME_INDEX);
            owned_item& item = weapons.emplace_back(item_of(owned_kind::weapon, gear_ref(gear_kind::weapon, weapon.get_id()), weapon.get_name(), order, 0,
                                                            weapon.is_ranged() ? 1 : 0, rarity_color(game->weapon_rarity_of(weapon.get_id())), 0, weapon.get_class()));
            if (const auto found = arms.find({weapon.is_ranged(), weapon.get_name()}); found != arms.end()) {
                item.set_bowgun(found->second);
                item.set_owned(true);
            }
        }
    }
    lists[0]->model()->set_items(std::move(materials), icons);
    lists[1]->model()->set_items(std::move(decorations), icons);
    lists[2]->model()->set_items(std::move(armor), icons);
    lists[3]->model()->set_items(std::move(weapons), icons);
    money->set_money(game != nullptr ? owned.get_money() : std::nullopt);
    const bool sex_known = game != nullptr && owned.get_sex().has_value();
    sex_value->setText(sex_known && *owned.get_sex() == search_logic::hunter_sex::female ? qtTrId("hunter.female") : qtTrId("hunter.male"));
    sex_caption->setVisible(sex_known);
    sex_value->setVisible(sex_known);
    show_counts();
}

void owned_page::show_counts() {
    const std::array<QString, 4> names = {qtTrId("cost.materials"), qtTrId("owned.decorations"), qtTrId("owned.armor"), qtTrId("owned.weapons")};
    for (std::size_t kind = 0; kind < lists.size(); kind++) {
        kinds->setTabText(static_cast<int>(kind), u"%1 (%2)"_s.arg(names.at(kind)).arg(lists.at(kind)->model()->owned_count()));
    }
}

void owned_page::show_read_at(const std::string& read_at_utc) {
    last_read_at = read_at_utc;
    read_file_time.reset();
    const QDateTime when = QDateTime::fromString(QString::fromStdString(read_at_utc), Qt::ISODate);
    read_at->setText(when.isValid() ? qtTrId("owned.read-at").arg(QLocale().toString(when.toLocalTime(), QLocale::ShortFormat)) : QString());
}

void owned_page::show_error(const std::optional<notices::notice_text>& text) {
    shown_action = notice_action::none;
    if (text) {
        error->show_notice(notice_kind::error, *text);
    }
    else {
        error->clear();
    }
}

void owned_page::write(const std::vector<owned_item>& changed) {
    show_counts();
    // a write that fails says so again
    show_error(std::nullopt);
    writing = true;
    (void) state->write([&](user_data::owned_records& store) {
        for (const owned_item& item : changed) {
            switch (item.get_kind()) {
                case owned_kind::material:
                    store.set_material(item.get_name(), item.get_count());
                    break;
                case owned_kind::decoration:
                    store.set_decoration(item.get_name(), item.get_count(), item.get_attached());
                    break;
                case owned_kind::armor:
                    store.set_armor(item.get_number(), item.get_name(), item.is_owned() ? std::optional<int>(item.get_level()) : std::nullopt);
                    break;
                case owned_kind::weapon:
                    store.set_weapon(item.get_number() != 0, item.get_name(),
                                     item.is_owned() ? std::optional<std::optional<data_structures::bowgun_state>>(item.get_bowgun()) : std::nullopt);
                    break;
            }
        }
    });
    writing = false;
}

std::vector<std::pair<QString, int>> owned_page::hunter_items() const {
    std::vector<std::pair<QString, int>> items;
    for (int row = 0; row < hunter->count(); row++) {
        items.emplace_back(hunter->itemText(row), hunter->itemData(row).toInt());
    }
    return items;
}

void owned_page::reset() {
    undo_point point{state->get(), std::nullopt, save_path->text(), hunter_items()};
    const bool written = state->write([&](user_data::owned_records& store) {
        point.source = store.load_save_source();
        store.restore_owned(std::nullopt, user_data::owned_list({}, {}, {}, {}));
    });
    if (!written) {
        return;
    }
    save_path->clear();
    hunter->clear();
    show_read_at("");
    before = std::move(point);
    error->show_notice(notice_kind::info, notices::just(qtTrId("owned.reset-successful")), qtTrId("common.undo"));
    shown_action = notice_action::undo;
}

void owned_page::undo() {
    if (!before.has_value()) {
        return;
    }
    const undo_point point = *before;
    const bool written = state->write([&](user_data::owned_records& store) { store.restore_owned(point.source, point.list); });
    // the error of the state replaces the Undo, the list stays as the reading or reset left it
    if (!written) {
        return;
    }
    save_path->setText(point.path);
    hunter->clear();
    for (const auto& [name, slot] : point.hunters) {
        hunter->addItem(name, slot);
    }
    if (point.source.has_value()) {
        hunter->setCurrentIndex(std::max(0, hunter->findData(point.source->get_hunter())));
    }
    show_read_at(point.source.has_value() ? point.source->get_read_at() : "");
}

void owned_page::forget_undo() {
    before.reset();
    if (shown_action == notice_action::undo) {
        show_error(std::nullopt);
    }
}

void owned_page::check_save() {
    if (game == nullptr || last_read_at.empty() || save_path->text().isEmpty()) {
        return;
    }
    const QDateTime read = QDateTime::fromString(QString::fromStdString(last_read_at), Qt::ISODate);
    const QFileInfo file(save_path->text());
    // a time remembered at the reading is compared as it is, else the time of a reading with whole seconds
    const bool changed = read_file_time.has_value() ? file.lastModified() != *read_file_time
                                                    : file.lastModified().toSecsSinceEpoch() > read.toSecsSinceEpoch();
    if (read.isValid() && file.exists() && changed && closed_file_time != file.lastModified()) {
        error->show_notice(notice_kind::info, notices::just(qtTrId("owned.save-changed")), qtTrId("owned.read-save"));
        shown_action = notice_action::read_again;
    }
}
