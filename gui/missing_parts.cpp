#include "missing_parts.h"

#include <algorithm>

#include <QHBoxLayout>
#include <QLabel>
#include <QWidget>

#include "card_parts.h"
#include "flow_layout.h"

using namespace Qt::Literals::StringLiterals;

namespace missing_parts {
    std::vector<std::string> used_missing_names(const user_data::saved_set& set, const std::vector<user_data::missing_name>& missing,
                                                const std::vector<std::string>& extra) {
        std::vector<std::string> used(set.get_pieces().begin(), set.get_pieces().end());
        for (const auto& jewels : {set.get_equipped_decorations(), set.get_plate_decorations()}) {
            for (const auto& [name, count] : jewels) {
                used.push_back(name);
            }
        }
        used.insert(used.end(), set.get_reached_thresholds().begin(), set.get_reached_thresholds().end());
        used.insert(used.end(), extra.begin(), extra.end());
        std::vector<std::string> names;
        for (const user_data::missing_name& name : missing) {
            if (std::ranges::contains(used, name.get_name()) && !std::ranges::contains(names, name.get_name())) {
                names.push_back(name.get_name());
            }
        }
        return names;
    }

    QStringList fill_header(QWidget* header, QHBoxLayout* row, const user_data::saved_set& set, const std::vector<std::string>& missing_names, QLabel* title) {
        QStringList texts;
        row->addWidget(card_parts::defence_label("—", true, header));
        texts.append("—");
        if (title != nullptr) {
            row->addWidget(title);
        }
        auto* chips_area = new QWidget(header);
        auto* chips = new flow_layout(6, chips_area);
        for (const std::string& name : missing_names) {
            const QString text = qtTrId("saved.missing").arg(QString::fromStdString(name));
            chips->addWidget(card_parts::chip_label(text, "penalty", chips_area));
            texts.append(text);
        }
        row->addWidget(chips_area, 1, Qt::AlignVCenter);
        int count = 0;
        for (const auto& jewels : {set.get_equipped_decorations(), set.get_plate_decorations()}) {
            for (const auto& [name, jewel_count] : jewels) {
                count += jewel_count;
            }
        }
        row->addWidget(card_parts::muted_label(card_parts::decos_text(count), header));
        texts.append(card_parts::decos_text(count));
        return texts;
    }
}
