#include "quest_details.h"

#include <QBoxLayout>
#include <QLocale>

#include "cost_text.h"
#include "link_table.h"
#include "rank_words.h"
#include "source_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    constexpr int BETWEEN = 40;

    // the lines are as wide as the screen of the game
    QString in_one_line(const std::string& text) {
        return QString::fromStdString(text).replace(u'\n', u' ');
    }

    QString money(const int value) {
        return money_text(static_cast<std::uint64_t>(value));
    }
}

quest_details::quest_details(std::shared_ptr<const reference_data> data_arg, const int quest, QWidget* parent)
    : thing_details(data_arg, {user_data::reference_kind::quest, quest}, in_one_line(data_arg->get_book().quest(quest).get_texts().get_description()), parent) {
    const user_data::quest_page& page = get_data().get_book().quest(quest);
    const user_data::quest_terms& terms = page.get_terms();
    rows()->addSpacing(PART_GAP);
    add_facts(rows(), {
        {qtTrId("quest.given-by"), rank_words::place(page.get_sign())},
        {qtTrId("quest.rank"), rank_words::rank_name(page.get_sign().get_rank())},
        {qtTrId("quest.goal"), in_one_line(page.get_texts().get_goal())},
        {qtTrId("quest.client"), in_one_line(page.get_texts().get_client())},
        {qtTrId("quest.requires"), in_one_line(terms.get_requirement())},
        {qtTrId("quest.time"), qtTrId("quest.minutes").arg(terms.get_minutes())},
        {qtTrId("quest.money"), money(terms.get_reward())},
        {qtTrId("quest.fee"), money(terms.get_fee())},
        {qtTrId("quest.penalty"), money(terms.get_penalty())},
    });
    both = new QBoxLayout(QBoxLayout::LeftToRight);
    rows()->addLayout(both);
    rewards = new QVBoxLayout();
    both->addLayout(rewards);
    add_rewards(page);
    box = new QVBoxLayout();
    both->addLayout(box);
    add_supplies(page);
    both->addStretch(1);
    rows()->addStretch(1);
}

void quest_details::add_rewards(const user_data::quest_page& quest) {
    link_table* table = new_table(3);
    for (const user_data::quest_reward& reward : quest.get_rewards()) {
        add_table_heading(table, source_words::reward_name(reward));
        for (const user_data::chance_row& row : reward.get_rows()) {
            add_table_row(table, {item_cell(row.get_item_id()), table_cell::number(source_words::amount(row.get_amount())), table_cell::number(source_words::chance(row.get_chance()))});
        }
    }
    table->finish();
    rewards->addSpacing(PART_GAP);
    rewards->addWidget(table);
    rewards->addStretch(1);
}

void quest_details::add_supplies(const user_data::quest_page& quest) {
    if (quest.get_supplies().empty()) {
        return;
    }
    link_table* table = new_table(2);
    add_table_heading(table, qtTrId("quest.supply-box"));
    for (const user_data::supply_row& row : quest.get_supplies()) {
        add_table_row(table, {item_cell(row.get_item_id()), table_cell::number(source_words::amount(row.get_amount()))});
    }
    table->finish();
    box->addSpacing(PART_GAP);
    box->addWidget(table);
    box->addStretch(1);
}

void quest_details::fit(const int width) {
    const QMargins edges = rows()->contentsMargins();
    const bool beside = edges.left() + rewards->sizeHint().width() + BETWEEN + box->sizeHint().width() + edges.right() <= width;
    both->setDirection(beside ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    both->setSpacing(beside ? BETWEEN : 0);
}
