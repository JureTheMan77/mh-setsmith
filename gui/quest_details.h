//
// A quest in the reference: what the game tells of it, what it gives and the box at the camp
//

#ifndef SETSMITH_QUEST_DETAILS_H
#define SETSMITH_QUEST_DETAILS_H

#include <memory>
#include <optional>
#include <set>

#include "column_pair.h"
#include "thing_details.h"

class quest_details : public thing_details {
    Q_OBJECT

private:
    std::optional<column_pair> columns; // the rewards and the box

    void add_creatures(const user_data::quest_page& quest);
    void add_changes(const user_data::quest_page& quest);
    void add_rewards(const user_data::quest_page& quest);
    void add_supplies(const user_data::quest_page& quest);

public:
    // cleared has the bits of the save, without any the page does not tell
    quest_details(std::shared_ptr<const reference_data> data, int quest, const std::set<int>& cleared, QWidget* parent);

    // the box stands beside the rewards while there is room
    void fit(int width) override;
};

#endif //SETSMITH_QUEST_DETAILS_H
