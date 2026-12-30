#include "mixed_fight.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>

namespace user_data {
    namespace {
        // what a target took over the whole course
        struct taken_part {
            double fought = 0; // so many times the fight on it
            double times = 0; // its damage
            double raised = 1; // and the raw part of that
            double total = 0;
        };

        class shot_list {
        private:
            std::vector<fired_shots> shots;

        public:
            void add(const std::string& name, const int charge, const double count, const damage_split& damage) {
                const auto same = std::ranges::find_if(shots, [&](const fired_shots& other) { return other.get_name() == name && other.get_charge() == charge; });
                if (same == shots.end()) {
                    shots.emplace_back(name, charge, count, damage);
                    return;
                }
                damage_split sum = damage;
                sum.add(same->get_damage());
                *same = fired_shots(name, charge, count + same->get_count(), sum);
            }

            [[nodiscard]] std::vector<fired_shots> take() {
                return std::move(shots);
            }
        };

        damage_split scaled(const damage_split& whole, const double times) {
            damage_split out;
            out.add(whole, times);
            return out;
        }
    }

    damage_result mixed_fight(const std::vector<std::pair<std::size_t, damage_result>>& fights, const course_result& course, const std::vector<load_shot>& loads) {
        damage_split damage;
        shot_list shots;
        for (const course_share& share : course.get_shares()) {
            if (share.load && share.frames > 0) {
                const load_shot& one = loads.at(*share.load);
                const double count = share.frames / one.frames;
                const damage_split sum = scaled(one.damage.at(share.option).raised(share.raised), count * share.taken);
                damage.add(sum);
                shots.add(one.name, one.charge, count, sum);
            }
        }

        std::vector<std::pair<taken_part, const damage_result*>> order;
        std::map<std::size_t, double> by_part;
        for (const auto& [option, fight] : fights) {
            taken_part taken;
            double raised = 0;
            for (const course_share& share : course.get_shares()) {
                if (share.option == option && !share.load) {
                    const double times = share.frames / fight.get_frames();
                    taken.fought += times;
                    taken.times += times * share.taken;
                    raised += times * share.taken * share.raised;
                }
            }
            if (taken.times > 0) {
                taken.raised = raised / taken.times;
                taken.total = fight.get_damage().raised(taken.raised).get_total() * taken.times;
                by_part[fight.get_part()] += taken.total;
                order.emplace_back(taken, &fight);
            }
        }
        damage.add_other(damage_source::poison, course.get_poison());
        damage.add_other(damage_source::sleep, course.get_sleep_hits());
        if (order.empty()) {
            return damage_result(damage, {}, 0, 0, false, 0, shots.take()).with_course(course);
        }
        std::ranges::stable_sort(order, std::greater{}, [&](const auto& one) { return std::pair(by_part.at(one.second->get_part()), one.first.total); });
        double sharpenings = 0;
        double reloads = 0;
        for (const auto& [taken, fight] : order) {
            sharpenings += taken.fought * fight->get_sharpenings();
            reloads += taken.fought * fight->get_reloads();
            damage.add(fight->get_damage().raised(taken.raised), taken.times);
            for (const fired_shots& one : fight->get_shots()) {
                shots.add(one.get_name(), one.get_charge(), one.get_count() * taken.fought, scaled(one.get_damage().raised(taken.raised), taken.times));
            }
        }
        const damage_result& main = *order.front().second;
        const auto whole = [](const double count) { return static_cast<int>(std::lround(count)); };
        // the songs end while the hunter gets out of the way too
        const int recitals = whole(main.get_recitals() * course.get_frames() / main.get_frames());
        return damage_result(damage, main.get_moves(), main.get_part(), whole(sharpenings), main.is_bouncing(), recitals, shots.take(), whole(reloads)).with_course(course);
    }
} // user_data
