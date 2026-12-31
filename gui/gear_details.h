//
// A decoration, piece or weapon in the reference: its values, how it is made and what it becomes
//

#ifndef SETSMITH_GEAR_DETAILS_H
#define SETSMITH_GEAR_DETAILS_H

#include <memory>
#include <vector>

#include "search_session/gear_ref.h"
#include "search_session/smithy_recipe.h"
#include "sourced_details.h"

class gear_stats;

class gear_details : public sourced_details {
    Q_OBJECT

private:
    // the values and the ways to get it, beside each other or one under the other
    QBoxLayout* both = nullptr;
    QBoxLayout* side = nullptr;
    QBoxLayout* ways = nullptr;
    gear_stats* stats = nullptr;

    void add_recipe(QBoxLayout* to, const user_data::smithy_recipe& recipe);
    void add_materials(QBoxLayout* to, const std::vector<data_structures::material_amount>& materials, const std::vector<int>& keys);
    void add_weapon_ways(QBoxLayout* to, int weapon);
    // the tree of its upgrades, nothing for a weapon without any
    void add_family(int weapon);

public:
    gear_details(std::shared_ptr<const reference_data> data, const user_data::reference_subject& subject, const user_data::gear_ref& gear, user_data::rank_filter filter, QWidget* parent);

    void fit(int width) override;
};

#endif //SETSMITH_GEAR_DETAILS_H
