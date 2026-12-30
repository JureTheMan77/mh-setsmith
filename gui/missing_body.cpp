#include "missing_body.h"

#include <algorithm>
#include <functional>
#include <ranges>
#include <utility>

#include <QApplication>
#include <QGridLayout>
#include <QLabel>
#include <QStringList>
#include <QVBoxLayout>

#include "card_colours.h"
#include "card_parts.h"
#include "flow_layout.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    QString saved_jewels_text(const std::vector<user_data::saved_set::decoration_count>& jewels) {
        QStringList parts;
        for (const auto& [name, count] : jewels) {
            parts.append(count > 1 ? u"%1× %2"_s.arg(count).arg(QString::fromStdString(name)) : QString::fromStdString(name));
        }
        return parts.join(" · ");
    }
}

using namespace card_parts;

missing_body::missing_body(const user_data::saved_set& set, const std::vector<std::string>& missing_names, std::shared_ptr<const game_icons> icons, QWidget* top_row,
                           QWidget* parent)
    : QWidget(parent) {
    icons = or_none(std::move(icons));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    layout->addWidget(rule(this));
    if (top_row != nullptr) {
        layout->addWidget(top_row);
    }
    auto* pieces = new QGridLayout();
    pieces->setHorizontalSpacing(10);
    pieces->setVerticalSpacing(4);
    pieces->setColumnStretch(1, 1);
    for (const auto& [index, type] : std::views::enumerate(PIECE_TYPES)) {
        const std::string& name = set.get_pieces().at(index);
        const int row = static_cast<int>(index);
        // the grey is worked out at each drawing, so that a new palette draws it again
        pieces->addWidget(pixmap_label([icons, type](const qreal ratio) { return icons->piece(type, muted_colour(QApplication::palette()), PIECE_ICON, ratio); },
                                       QString(), PIECE_ICON, this),
                          row, 0);
        const bool missing = std::ranges::contains(missing_names, name);
        pieces->addWidget(missing ? chip_label(qtTrId("saved.missing").arg(QString::fromStdString(name)), "penalty", this) : text_label(QString::fromStdString(name), this),
                          row, 1, Qt::AlignLeft);
    }
    layout->addLayout(pieces);
    layout->addWidget(rule(this));
    auto* facts = new QGridLayout();
    facts->setHorizontalSpacing(12);
    facts->setColumnStretch(1, 1);
    QString jewels = saved_jewels_text(set.get_equipped_decorations());
    if (!set.get_plate_decorations().empty()) {
        jewels += (jewels.isEmpty() ? QString() : u" · "_s) + qtTrId("saved.plate-decorations").arg(saved_jewels_text(set.get_plate_decorations()));
    }
    facts->addWidget(muted_label(qtTrId("owned.decorations"), this), 0, 0);
    facts->addWidget(text_label(jewels.isEmpty() ? qtTrId("common.none") : jewels, this), 0, 1);
    auto* skills_area = new QWidget(this);
    auto* skills = new flow_layout(6, skills_area);
    for (const std::string& name : set.get_reached_thresholds()) {
        skills->addWidget(chip_label(QString::fromStdString(name), std::ranges::contains(missing_names, name) ? "penalty" : "wanted", skills_area));
    }
    facts->addWidget(muted_label(qtTrId("skills.skills"), this), 1, 0, Qt::AlignTop);
    facts->addWidget(skills_area, 1, 1);
    layout->addLayout(facts);
}
