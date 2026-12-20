//
// what a search must leave out: pieces, decorations and materials by name, pieces by rarity
//

#ifndef MHFU_SET_SEARCH_EXCLUSIONS_H
#define MHFU_SET_SEARCH_EXCLUSIONS_H

#include <string>
#include <utility>
#include <vector>

namespace data_structures {
    class exclusions {
    public:
        static constexpr int LOWEST_RARITY = 1;
        static constexpr int HIGHEST_RARITY = 10;

    private:
        std::vector<std::string> piece_names;
        std::vector<std::string> decoration_names;
        std::vector<std::string> material_names;
        int min_rarity = LOWEST_RARITY;
        int max_rarity = HIGHEST_RARITY;

    public:
        // leaves nothing out
        exclusions() = default;

        exclusions(std::vector<std::string> piece_names, std::vector<std::string> decoration_names, std::vector<std::string> material_names, const int min_rarity,
                   const int max_rarity)
            : piece_names(std::move(piece_names)), decoration_names(std::move(decoration_names)), material_names(std::move(material_names)), min_rarity(min_rarity),
              max_rarity(max_rarity) {
        }

        [[nodiscard]] const std::vector<std::string>& get_piece_names() const {
            return piece_names;
        }

        [[nodiscard]] const std::vector<std::string>& get_decoration_names() const {
            return decoration_names;
        }

        [[nodiscard]] const std::vector<std::string>& get_material_names() const {
            return material_names;
        }

        [[nodiscard]] int get_min_rarity() const {
            return min_rarity;
        }

        [[nodiscard]] int get_max_rarity() const {
            return max_rarity;
        }

        [[nodiscard]] bool operator==(const exclusions& other) const = default;
    };
} // data_structures

#endif //MHFU_SET_SEARCH_EXCLUSIONS_H
