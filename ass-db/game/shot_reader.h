//
// The tables of shells, ammo, arrows and coatings in the EBOOT and the overlay game_task.
//

#ifndef MHFU_ASS_DB_SHOT_READER_H
#define MHFU_ASS_DB_SHOT_READER_H

#include <string>
#include <vector>

#include "loaded_module.h"
#include "shot.h"

namespace game {
    // every reader throws runtime_error on a record the game does not have

    // of the blade classes only
    [[nodiscard]] std::vector<class_factor> read_class_factors(const loaded_module& task);

    [[nodiscard]] std::vector<shell> read_shells(const loaded_module& task);

    // the row of a shell divided by three
    [[nodiscard]] std::vector<shell> read_wyvern_fires(const loaded_module& task);

    // the ammo that hurts a monster
    [[nodiscard]] std::vector<ammo> read_ammo(const loaded_module& eboot, const loaded_module& task, const std::vector<std::string>& item_names);

    [[nodiscard]] std::vector<arrow> read_arrows(const loaded_module& task);

    // the poison of an arrow by the kind of the shot
    [[nodiscard]] std::vector<int> read_arrow_poison(const loaded_module& task);

    // the row of a shell a Gunlance record names
    [[nodiscard]] int check_shell_row(int row);

    // of a ranged weapon by its index
    [[nodiscard]] std::vector<loaded_ammo> read_loaded_ammo(const loaded_module& eboot, int weapon);
    [[nodiscard]] std::vector<rapid_fire> read_rapid_fire(const loaded_module& eboot, int weapon);
    [[nodiscard]] std::vector<coating> read_coatings(const loaded_module& eboot, int weapon);
}

#endif //MHFU_ASS_DB_SHOT_READER_H
