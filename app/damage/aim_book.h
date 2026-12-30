//
// The aims at one monster by what is shot at it. They take a while to find, so each is found once, when it is first asked for. Threads that wait for the same ones look for them together.
//

#ifndef MHFU_APP_AIM_BOOK_H
#define MHFU_APP_AIM_BOOK_H

#include <cstddef>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <tuple>
#include <utility>
#include <vector>

#include "aim_search.h"
#include "ammo.h"
#include "blast.h"
#include "body_sphere.h"
#include "move_book.h"
#include "shell_deviation.h"
#include "shell_shape.h"
#include "search_session/bowgun_stats.h"
#include "shot_aim.h"
#include "target_part.h"

namespace user_data {
    class aim_book {
    private:
        // the kind of the shot, the charge, whether it is strong from near and the skill
        using arrow_key = std::tuple<int, int, bool, shell_deviation>;

        struct known_aims {
            std::vector<std::vector<shot_aim>> without_body;
            std::unique_ptr<const aim_search> search; // nothing without a body

            [[nodiscard]] const std::vector<shot_aim>& at(const std::size_t part) const {
                return (search != nullptr ? search->found() : without_body).at(part);
            }
        };

        // the levels of Clust S only differ in how many bombs there are
        struct ammo_aims {
            flying_piece shot;
            blast explosion;
            known_aims aims;
        };

        //// these fields cannot be changed
        std::vector<body_sphere> body;
        std::vector<target_part> parts;
        ////

        // several threads ask one monster, the aims are looked for outside of it
        mutable std::mutex guard;
        mutable std::map<arrow_key, known_aims> of_arrows;
        mutable std::deque<ammo_aims> of_ammo; // what is given out stays where it is
        mutable std::map<int, std::vector<int>> shell_fires; // by the kind of the shells

        // every hit on the part itself, each piece of the shot hits that often
        [[nodiscard]] std::vector<std::vector<shot_aim>> aims_without_body(const std::vector<flying_piece>& shot, const blast& explosion, const std::vector<double>& usual) const;
        [[nodiscard]] known_aims aims(const std::vector<flying_piece>& shot, const blast& explosion, const std::vector<double>& usual) const;

        [[nodiscard]] int fire_at(std::size_t part, int key, const std::vector<shell_shape>& shell, const move_book& book) const;

    public:
        aim_book(std::vector<body_sphere> body, std::vector<target_part> parts);

        [[nodiscard]] const std::vector<body_sphere>& get_body() const {
            return body;
        }

        // without a body every part can be hit
        [[nodiscard]] bool can_hit(std::size_t part) const;

        // empty when this shot cannot hit the part first, with Close Range Coating it is strong from near
        [[nodiscard]] const std::vector<shot_aim>& arrows_at(std::size_t part, int shot_kind, int charge, const move_book& book, bool close_range = false, shell_deviation deviation = shell_deviation::usual) const;
        [[nodiscard]] const std::vector<shot_aim>& ammo_at(std::size_t part, const ammo& one, const bowgun_stats& gun) const;

        // the most fire let through where a shell or Wyvern's Fire can hit while the lance hits the part
        [[nodiscard]] int shell_fire_at(std::size_t part, int shell_kind, const move_book& book) const;
        [[nodiscard]] int wyvern_fire_at(std::size_t part, const move_book& book) const;
    };
} // user_data

#endif //MHFU_APP_AIM_BOOK_H
