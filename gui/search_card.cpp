#include "search_card.h"

#include <array>
#include <utility>

#include <QIcon>
#include <QDateTime>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMouseEvent>
#include <QPushButton>
#include <QVBoxLayout>

#include "flow_layout.h"
#include "name_length.h"
#include "saved_search_state.h"
#include "user_data/condition_tree.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    QString local_time(const std::string& utc) {
        const QDateTime time = QDateTime::fromString(QString::fromStdString(utc), Qt::ISODate);
        return time.isValid() ? QLocale().toString(time.toLocalTime(), QLocale::ShortFormat) : QString::fromStdString(utc);
    }

    QString sets_text(const std::size_t count) {
        return count == 0 ? qtTrId("saved.no-sets") : qtTrId("count.sets", static_cast<int>(count));
    }

    QString hunter_text(const user_data::search_conditions& conditions) {
        const QString weapon = conditions.get_weapon_name().empty() ? qtTrId("saved.weapon-slots", conditions.get_weapon_decoration_slots())
                                                                    : qtTrId("saved.weapon").arg(QString::fromStdString(conditions.get_weapon_name()));
        return QStringList{conditions.is_blademaster() ? qtTrId("saved.blademaster") : qtTrId("saved.gunner"),
                           conditions.is_male() ? qtTrId("saved.male") : qtTrId("saved.female"), weapon}
            .join(", ");
    }

    QString limits_text(const user_data::search_conditions& conditions) {
        const int penalties = conditions.get_max_negative_thresholds();
        const QString penalty_part = penalties == user_data::ANY_PENALTIES ? qtTrId("saved.any-penalties") : qtTrId("saved.max-penalties").arg(penalties);
        const data_structures::exclusions& excluded = conditions.get_excluded();
        return qtTrId("saved.limits")
            .arg(penalty_part)
            .arg(excluded.get_min_rarity())
            .arg(excluded.get_max_rarity())
            .arg(QLocale().toString(static_cast<qulonglong>(conditions.get_max_solutions())));
    }

    QString leave_out_text(const data_structures::exclusions& excluded) {
        return QStringList{qtTrId("count.pieces", static_cast<int>(excluded.get_piece_names().size())),
                           qtTrId("count.decorations", static_cast<int>(excluded.get_decoration_names().size())),
                           qtTrId("count.materials", static_cast<int>(excluded.get_material_names().size()))}
            .join(", ");
    }

    QLabel* named_label(const QString& text, const char* name, QWidget* parent) {
        auto* label = new QLabel(text, parent);
        label->setObjectName(name);
        return label;
    }
}

search_card::search_card(const user_data::search_summary& summary, saved_search_state* searches, QWidget* parent)
    : QFrame(parent), id(summary.get_id()), name_text(QString::fromStdString(summary.get_name())), shown(summary), searches(searches) {
    // the frame of the saved set cards
    setObjectName("set_card");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->addWidget(build_header(summary));
    body = build_body(summary);
    body->hide();
    layout->addWidget(body);
}

QWidget* search_card::build_header(const user_data::search_summary& summary) {
    header = new QWidget(this);
    header->setObjectName("search_header");
    auto* row = new QHBoxLayout(header);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(8);
    title = named_label(name_text, "search_title", header);
    QFont bold = title->font();
    bold.setBold(true);
    title->setFont(bold);
    row->addWidget(title, 0, Qt::AlignTop);
    // many skills wrap into more rows, so Open stays in a narrow tab
    auto* chips_area = new QWidget(header);
    auto* chips = new flow_layout(6, chips_area);
    for (const std::string& skill : user_data::leaf_names(summary.get_conditions().get_condition())) {
        auto* chip = new QLabel(QString::fromStdString(skill), chips_area);
        chip->setProperty("chip", "wanted");
        chips->addWidget(chip);
    }
    auto* count = named_label(sets_text(summary.get_set_count()), "search_count", chips_area);
    count->setProperty("muted", true);
    chips->addWidget(count);
    row->addWidget(chips_area, 1);
    open_button = new QPushButton(qtTrId("saved.open"), header);
    open_button->setObjectName("search_open");
    open_button->setIcon(QIcon::fromTheme("document-open"));
    row->addWidget(open_button, 0, Qt::AlignTop);
    connect(open_button, &QPushButton::clicked, this, [this] { Q_EMIT open_requested(id); });
    return header;
}

QWidget* search_card::build_body(const user_data::search_summary& summary) {
    auto* part = new QWidget(this);
    part->setObjectName("search_body");
    auto* grid = new QGridLayout(part);
    grid->setContentsMargins(0, 6, 0, 0);
    grid->setHorizontalSpacing(12);
    const user_data::search_conditions& conditions = summary.get_conditions();
    const std::array<std::pair<QString, QLabel*>, 4> rows = {{
        {qtTrId("hunter.hunter"), named_label(hunter_text(conditions), "search_hunter", part)},
        {qtTrId("limits.limits"), named_label(limits_text(conditions), "search_limits", part)},
        {qtTrId("leave-out.leave-out"), named_label(leave_out_text(conditions.get_excluded()), "search_leave_out", part)},
        {qtTrId("saved.saved"), named_label(local_time(summary.get_saved_at()), "search_saved", part)},
    }};
    int at = 0;
    for (const auto& [key, value] : rows) {
        auto* label = new QLabel(key, part);
        label->setProperty("muted", true);
        grid->addWidget(label, at, 0);
        grid->addWidget(value, at, 1);
        at++;
    }
    auto* name_row = new QHBoxLayout;
    auto* name = new QLineEdit(part);
    name->setObjectName("search_name");
    show_whole_name(name, name_text);
    name_row->addWidget(name, 1);
    auto* remove = new QPushButton(qtTrId("common.delete"), part);
    remove->setObjectName("search_delete");
    remove->setIcon(QIcon::fromTheme("edit-delete"));
    name_row->addWidget(remove);
    grid->addWidget(new QLabel(qtTrId("common.name"), part), at, 0);
    grid->addLayout(name_row, at, 1);
    grid->setColumnStretch(1, 1);
    connect(name, &QLineEdit::editingFinished, this, [this, name] {
        QString typed = name->text().trimmed();
        // a search always has a name, an empty one takes the suggested one
        if (typed.isEmpty()) {
            typed = QString::fromStdString(shown.get_conditions().suggested_name());
        }
        if (typed != name_text) {
            // the list read after the rename finds this card by its new name
            const QString before = std::exchange(name_text, typed);
            if (!searches->rename(id, typed.toStdString())) {
                name_text = before;
            }
            title->setText(name_text);
        }
        show_whole_name(name, name_text);
    });
    connect(remove, &QPushButton::clicked, this, [this] { (void) searches->remove(id); });
    return part;
}

bool search_card::shows(const user_data::search_summary& summary) const {
    return summary.get_id() == id && summary.get_name() == name_text.toStdString() && summary.get_saved_at() == shown.get_saved_at() &&
        summary.get_set_count() == shown.get_set_count() && summary.get_conditions() == shown.get_conditions();
}

void search_card::set_open_enabled(const bool enabled) {
    open_button->setEnabled(enabled);
}

void search_card::toggle() {
    body->setVisible(body->isHidden());
}

void search_card::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && header->geometry().contains(event->position().toPoint())) {
        toggle();
        event->accept();
        return;
    }
    QFrame::mouseReleaseEvent(event);
}
