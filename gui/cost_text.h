//
// How the cost of a card writes money and materials.
//

#ifndef SETSMITH_COST_TEXT_H
#define SETSMITH_COST_TEXT_H

#include <cstdint>
#include <vector>

#include <QString>

#include "search_session/material_need.h"

// 511,920z in the locale of the window
[[nodiscard]] QString money_text(std::uint64_t value);

// the tone of the hunter's money beside a cost: good when it pays, bad when it does not, none when it pays only the known part
[[nodiscard]] QString money_tone(std::uint64_t money, std::uint64_t total, bool price_unknown);

// "HvyFatalisCrmShl 4/9", "7/7 ✓" when the hunter has enough
[[nodiscard]] QString need_text(const user_data::material_need& material, bool mark_covered = true);

// joined by a dot, "–" for none
[[nodiscard]] QString needs_text(const std::vector<user_data::material_need>& materials, bool mark_covered = true);

#endif //SETSMITH_COST_TEXT_H
