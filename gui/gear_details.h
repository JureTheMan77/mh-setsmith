//
// A decoration, piece or weapon in the reference: its values, how it is made and what it becomes
//

#ifndef SETSMITH_GEAR_DETAILS_H
#define SETSMITH_GEAR_DETAILS_H

#include <memory>
#include <vector>

#include "search_session/gear_ref.h"
#include "search_session/smithy_recipe.h"
#include "thing_details.h"

class gear_details : public thing_details {
    Q_OBJECT

private:
    void add_recipe(QBoxLayout* to, const user_data::smithy_recipe& recipe);
    void add_materials(QBoxLayout* to, const std::vector<data_structures::material_amount>& materials, const std::vector<int>& keys);
    void add_weapon_ways(QBoxLayout* to, int weapon);
    // the tree of its upgrades, nothing for a weapon without any
    void add_family(int weapon);

public:
    gear_details(std::shared_ptr<const reference_data> data, const user_data::reference_subject& subject, const user_data::gear_ref& gear, QWidget* parent);
};

#endif //SETSMITH_GEAR_DETAILS_H
