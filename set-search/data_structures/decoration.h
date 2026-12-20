//
// Created by jure on 22. 02. 26.
//

#ifndef MHFU_SET_SEARCH_DECORATION_H
#define MHFU_SET_SEARCH_DECORATION_H
#include <map>
#include <string>
#include <utility>

namespace data_structures {
    class decoration {
    private:
        //// these fields cannot be changed
        int id;
        std::string name;
        int slot_size;
        std::map<int, int> skills_with_points;
        ////
    public:
        decoration(const int id, std::string name, const int slot_size)
            : id(id), name(std::move(name)), slot_size(slot_size) {
        }

        decoration(const int id, std::string name, const int slot_size, std::map<int, int> skills_with_points)
            : id(id), name(std::move(name)), slot_size(slot_size), skills_with_points(std::move(skills_with_points)) {
        }

        [[nodiscard]] int get_id() const {
            return id;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] int get_slot_size() const {
            return slot_size;
        }

        [[nodiscard]] const std::map<int, int>& get_skills_with_points() const {
            return skills_with_points;
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_DECORATION_H
