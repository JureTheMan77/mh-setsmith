//
// The aims at one monster by what is shot at it. They take a while to find, so each is found once, when it is first asked for.
//

#ifndef MHFU_APP_AIM_BOOK_H
#define MHFU_APP_AIM_BOOK_H

#include <array>
#include <cstddef>
#include <map>
#include <mutex>
#include <utility>
#include <vector>

#include "aim_search.h"
#include "ammo.h"
#include "body_sphere.h"
#include "move_book.h"
#include "shell_shape.h"
#include "shot_aim.h"
#include "target_part.h"

namespace user_data {
    class aim_book {
    private:
        // of an arrow the kind of the shot and the charge, of ammo its number and what the bowgun does to it
        using shot_key = std::array<double, 4>;

        //// these fields cannot be changed
        std::vector<body_sphere> body;
        std::vector<target_part> parts;
        ////

        // several threads ask one monster
        mutable std::mutex guard;
        mutable std::map<shot_key, std::vector<std::vector<shot_aim>>> found;
        mutable std::map<int, std::vector<int>> shell_fires; // by the kind of the shells

        // every hit on the part itself, where one that bounces goes nobody knows
        [[nodiscard]] std::vector<std::vector<shot_aim>> aims_without_body(const std::vector<flying_piece>& shot, double blast_radius) const;
        [[nodiscard]] std::vector<std::vector<shot_aim>> aims(const std::vector<flying_piece>& shot, double blast_radius) const;

        [[nodiscard]] int fire_at(std::size_t part, int key, const std::vector<shell_shape>& shell, const move_book& book) const;

    public:
        aim_book(std::vector<body_sphere> body, std::vector<target_part> parts);

        [[nodiscard]] const std::vector<body_sphere>& get_body() const {
            return body;
        }

        // without a body every part can be hit
        [[nodiscard]] bool can_hit(std::size_t part) const;

        // empty when this shot cannot hit the part first, with Close Range Coating it is strong from near
        [[nodiscard]] const std::vector<shot_aim>& arrows_at(std::size_t part, int shot_kind, int charge, const move_book& book, bool close_range = false) const;
        [[nodiscard]] const std::vector<shot_aim>& ammo_at(std::size_t part, const ammo& one, double shot_speed, double shot_reach) const;

        // the most fire let through where a shell or Wyvern's Fire can hit while the lance hits the part
        [[nodiscard]] int shell_fire_at(std::size_t part, int shell_kind, const move_book& book) const;
        [[nodiscard]] int wyvern_fire_at(std::size_t part, const move_book& book) const;
    };
} // user_data

#endif //MHFU_APP_AIM_BOOK_H
