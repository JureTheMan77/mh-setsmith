//
// the village elder quest that opens a stage of the Felyne beside the smithy
//

#ifndef MHFU_SET_SEARCH_FELYNE_QUEST_H
#define MHFU_SET_SEARCH_FELYNE_QUEST_H
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

namespace data_structures {
    class felyne_quest {
    private:
        //// these fields cannot be changed
        // 10xyy is quest yy of the village elder at x + 1 stars
        int id;
        std::string name;
        ////
    public:
        felyne_quest(const int id, std::string name) : id(id), name(std::move(name)) {
            if (id < 10001 || id > 10999 || id % 100 == 0) {
                throw std::invalid_argument(std::format("The quest {} is no quest of the village elder", id));
            }
        }

        [[nodiscard]] int get_id() const {
            return id;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] int get_star_level() const {
            return (id - 10000) / 100 + 1;
        }

        [[nodiscard]] int get_position() const {
            return id % 100;
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_FELYNE_QUEST_H
