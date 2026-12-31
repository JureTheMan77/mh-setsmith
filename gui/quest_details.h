//
// A quest in the reference: what the game tells of it, what it gives and the box at the camp
//

#ifndef SETSMITH_QUEST_DETAILS_H
#define SETSMITH_QUEST_DETAILS_H

#include <memory>

#include "thing_details.h"

class quest_details : public thing_details {
    Q_OBJECT

private:
    QBoxLayout* both = nullptr;
    QVBoxLayout* rewards = nullptr;
    QVBoxLayout* box = nullptr;

    void add_rewards(const user_data::quest_page& quest);
    void add_supplies(const user_data::quest_page& quest);

public:
    quest_details(std::shared_ptr<const reference_data> data, int quest, QWidget* parent);

    // the box stands beside the rewards while there is room
    void fit(int width) override;
};

#endif //SETSMITH_QUEST_DETAILS_H
