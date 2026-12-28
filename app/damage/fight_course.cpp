#include "fight_course.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <map>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

#include "class_plan.h"
#include "status_counter.h"

namespace user_data {
    namespace {
        constexpr double never = std::numeric_limits<double>::infinity();
        constexpr double noise = 1e-9;
        constexpr int most_steps = 100'000;

        // what the hunter does until the next event
        struct pace {
            std::vector<double> shares; // by option
            double damage = 0; // in a frame, the rank and the rage have taken their part
            double raised = 1;
            double taken = 1;
            std::array<double, status_count> doses{}; // without what drains
            double poison = 0;
        };

        class course {
        private:
            // everything a pace depends on
            using pace_key = std::tuple<bool, std::optional<status_kind>, std::array<int, status_count + 1>>;

            const target& monster; // both outlive the course
            const target_choice& choice;
            std::span<const option_rates> rates;
            strong_hit strongest;
            status_rules rules;
            std::array<std::optional<monster_status>, status_count> statuses;
            std::array<status_counter, status_count> counters;
            status_counter poison_counter;
            double poison_rate = 0; // of its ticks
            std::map<pace_key, pace> paces;

            double now = 0;
            double end;
            double health; // of a whole one, 0 when it never dies
            double lost = 0;
            double anger = 0;
            double enraged_until = 0;
            double poisoned_until = 0;
            std::optional<status_kind> lying;
            double lying_until = 0;
            double waking_rate = 0; // what the hunter does before the monster sleeps

            std::map<std::tuple<std::size_t, fight_phase, bool>, course_share> shares;
            double damage = 0;
            double of_poison = 0;
            double sleep_hits = 0;
            std::array<int, status_count> counts{};
            double enraged_frames = 0;
            int slain = 0;

            static std::size_t place_of(const status_kind kind) {
                return static_cast<std::size_t>(kind);
            }

            [[nodiscard]] bool is_enraged() const {
                return enraged_until > now;
            }

            [[nodiscard]] bool is_poisoned() const {
                return poisoned_until > now;
            }

            [[nodiscard]] double taken() const {
                return monster.get_rank().get_damage() * (is_enraged() ? monster.get_rage()->get_defence() : 1);
            }

            [[nodiscard]] fight_phase phase() const {
                return lying ? phase_of(*lying) : is_enraged() ? fight_phase::rage : fight_phase::calm;
            }

            [[nodiscard]] double raised_by(const status_kind kind) const {
                return 1 + statuses.at(place_of(kind))->get_raised() * (rules.raised - 1);
            }

            [[nodiscard]] chosen_shares chosen(const fight_phase phase, const std::vector<double>& worth) const {
                // the health of the parts goes down as the one of the monster
                const double defence = is_enraged() ? monster.get_rage()->get_defence() : 1;
                std::vector<double> to_parts;
                for (const option_rates& one : rates) {
                    to_parts.push_back(phase == fight_phase::calm || phase == fight_phase::rage ? one.to_part * defence : 0);
                }
                return choice.best(phase, worth, to_parts);
            }

            // what a dose is worth before the rank takes its part, against what the hunter does without it
            [[nodiscard]] double worth_of_dose(const status_kind kind, const double rate) const {
                const std::optional<monster_status>& status = statuses.at(place_of(kind));
                if (!status) {
                    return 0;
                }
                double more = 0;
                if (kind == status_kind::sleep) {
                    more = woken() - rate * waking_frames();
                }
                else {
                    std::vector<double> worth;
                    for (const option_rates& one : rates) {
                        worth.push_back(one.raw * raised_by(kind) + one.other);
                    }
                    more = status->get_length() * (chosen(phase_of(kind), worth).get_rate() - rate);
                }
                return std::max(more, 0.0) / counters.at(place_of(kind)).get_threshold();
            }

            [[nodiscard]] double woken() const {
                return strongest.raw * rules.asleep + strongest.other;
            }

            [[nodiscard]] double waking_frames() const {
                return rules.sleep_wait + strongest.frames;
            }

            [[nodiscard]] pace paced() const {
                pace out;
                out.taken = taken();
                out.raised = lying ? raised_by(*lying) : 1;
                std::vector<double> worth;
                const double of_dose = poison_counter.is_immune() ? 0 : poison_rate * monster.get_poison()->get_length() / (out.taken * poison_counter.get_threshold());
                for (const option_rates& one : rates) {
                    worth.push_back(one.raw * out.raised + one.other + poison_counter.kept_of(one.poison) * of_dose);
                }
                if (!lying) {
                    const double rate = chosen(phase(), worth).get_rate();
                    for (std::size_t kind = 0; kind < status_count; kind++) {
                        if (std::ranges::none_of(rates, [&](const option_rates& one) { return one.doses.at(kind).value > 0; })) {
                            continue;
                        }
                        const double more = worth_of_dose(static_cast<status_kind>(kind), rate);
                        for (std::size_t option = 0; option < rates.size(); option++) {
                            worth.at(option) += counters.at(kind).kept_of(rates[option].doses.at(kind)) * more;
                        }
                    }
                }
                out.shares = chosen(phase(), worth).get_shares();
                std::array<double, status_count + 1> values{};
                std::array<double, status_count + 1> hits{};
                for (std::size_t option = 0; option < rates.size(); option++) {
                    const double share = out.shares.at(option);
                    const option_rates& one = rates[option];
                    out.damage += share * (one.raw * out.raised + one.other) * out.taken;
                    for (std::size_t kind = 0; kind <= status_count; kind++) {
                        const dose_rate& doses = kind < status_count ? one.doses.at(kind) : one.poison;
                        values.at(kind) += share * doses.value;
                        hits.at(kind) += share > 0 && doses.gap > 0 ? share / doses.gap : 0;
                    }
                }
                const auto kept = [&](const status_counter& counter, const std::size_t kind) { return counter.kept_of({values.at(kind), hits.at(kind) > 0 ? 1 / hits.at(kind) : 0}); };
                for (std::size_t kind = 0; kind < status_count; kind++) {
                    out.doses.at(kind) = kept(counters.at(kind), kind);
                }
                out.poison = kept(poison_counter, status_count);
                return out;
            }

            [[nodiscard]] const pace& current() {
                pace_key key(is_enraged(), lying, {});
                for (std::size_t kind = 0; kind < status_count; kind++) {
                    std::get<2>(key).at(kind) = counters.at(kind).get_growths();
                }
                std::get<2>(key).at(status_count) = poison_counter.get_growths();
                const auto found = paces.find(key);
                return found != paces.end() ? found->second : paces.emplace(key, paced()).first->second;
            }

            // of the health that is gone, by the steps of monster_rage
            [[nodiscard]] std::size_t step() const {
                return health > 0 && lost > noise ? 1 + static_cast<std::size_t>((lost + noise) / health * monster_rage::steps) : 0;
            }

            [[nodiscard]] double frames_until(const double amount, const double rate) const {
                return rate > 0 ? std::max(amount, 0.0) / rate : never;
            }

            [[nodiscard]] double next_event(const pace& how, const bool sleeps) const {
                const double hits = sleeps ? 0 : how.damage;
                const double all = hits + (is_poisoned() ? poison_rate : 0);
                double out = end - now;
                const auto at_most = [&out](const double frames) { out = std::min(out, frames); };
                if (health > 0) {
                    at_most(frames_until(health - lost, all));
                }
                if (is_enraged()) {
                    at_most(enraged_until - now);
                }
                else if (monster.get_rage()) {
                    if (anger < monster.get_rage()->get_threshold()) {
                        at_most(frames_until(monster.get_rage()->get_threshold() - anger, hits * monster.get_rage()->get_factor(step())));
                    }
                    if (health > 0) {
                        at_most(step() == 0 && all > 0 ? 1 : frames_until(static_cast<double>(step()) * health / monster_rage::steps - lost, all));
                    }
                }
                if (is_poisoned()) {
                    at_most(poisoned_until - now);
                }
                else if (!sleeps) {
                    at_most(frames_until(poison_counter.get_left(), how.poison));
                }
                if (lying) {
                    at_most(lying_until - now);
                }
                for (std::size_t kind = 0; kind < status_count && !sleeps; kind++) {
                    if (statuses.at(kind) && lying != static_cast<status_kind>(kind)) {
                        at_most(frames_until(counters.at(kind).get_left(), how.doses.at(kind)));
                    }
                }
                return std::max(out, 0.0);
            }

            void pass(const pace& how, const double frames, const bool sleeps) {
                if (is_enraged()) {
                    enraged_frames += frames;
                }
                if (is_poisoned()) {
                    of_poison += poison_rate * frames;
                    damage += poison_rate * frames;
                    lost += poison_rate * frames;
                }
                if (!sleeps) {
                    for (std::size_t option = 0; option < how.shares.size(); option++) {
                        if (how.shares.at(option) > 0) {
                            course_share& share = shares.try_emplace({option, phase(), is_enraged()}, course_share{option, phase(), is_enraged(), 0, how.raised, how.taken}).first->second;
                            share.frames += how.shares.at(option) * frames;
                        }
                    }
                    strike(how.damage * frames);
                    is_poisoned() ? poison_counter.give_below(how.poison * frames) : poison_counter.give(how.poison * frames);
                    for (std::size_t kind = 0; kind < status_count; kind++) {
                        if (lying != static_cast<status_kind>(kind)) {
                            counters.at(kind).give(how.doses.at(kind) * frames);
                        }
                    }
                }
                now += frames;
            }

            void strike(const double amount) {
                damage += amount;
                if (monster.get_rage() && !is_enraged()) {
                    anger += amount * monster.get_rage()->get_factor(step());
                }
                lost += amount;
            }

            void stand_up() {
                if (lying) {
                    counters.at(place_of(*lying)).grow();
                    lying.reset();
                }
            }

            void lie_down(const status_kind kind) {
                stand_up();
                counters.at(place_of(kind)).empty();
                counts.at(place_of(kind))++;
                lying = kind;
                if (kind != status_kind::sleep) {
                    lying_until = now + statuses.at(place_of(kind))->get_length();
                    return;
                }
                // the next hit wakes it, the strongest one only when the wait pays
                const bool pays = woken() * taken() > waking_rate * waking_frames() && now + waking_frames() <= end;
                if (pays) {
                    lying_until = now + waking_frames();
                }
                else {
                    stand_up();
                }
            }

            void begin_again() {
                slain++;
                lost = 0;
                anger = 0;
                enraged_until = 0;
                poisoned_until = 0;
                lying.reset();
                poison_counter.restart();
                for (status_counter& one : counters) {
                    one.restart();
                }
            }

            void happen(const double rate) {
                if (enraged_until > 0 && enraged_until <= now + noise) {
                    enraged_until = 0;
                    anger = 0;
                }
                if (poisoned_until > 0 && poisoned_until <= now + noise) {
                    poisoned_until = 0;
                    poison_counter.grow();
                }
                if (lying && lying_until <= now + noise) {
                    if (lying == status_kind::sleep) {
                        const double hit = woken() * taken();
                        sleep_hits += hit;
                        strike(hit);
                    }
                    stand_up();
                }
                if (health > 0 && lost >= health - noise) {
                    // more than it had does not count
                    damage -= std::max(lost - health, 0.0);
                    if (slain == 0) {
                        end = std::max(now, fight_frames);
                    }
                    begin_again();
                    return;
                }
                if (!poison_counter.is_immune() && !is_poisoned() && poison_counter.get_left() <= noise) {
                    poison_counter.empty();
                    poisoned_until = now + monster.get_poison()->get_length();
                }
                waking_rate = rate;
                for (std::size_t kind = 0; kind < status_count; kind++) {
                    if (statuses.at(kind) && lying != static_cast<status_kind>(kind) && counters.at(kind).get_left() <= noise) {
                        lie_down(static_cast<status_kind>(kind));
                    }
                }
                // it gets up first
                if (monster.get_rage() && !is_enraged() && !lying && anger >= monster.get_rage()->get_threshold() - noise) {
                    enraged_until = now + monster.get_rage()->get_length();
                }
            }

        public:
            course(const target& monster, const target_choice& choice, const std::span<const option_rates> rates, const strong_hit& strongest, const status_rules& rules)
                : monster(monster), choice(choice), rates(rates), strongest(strongest), rules(rules), health(monster.get_rank().get_health()) {
                const int growths = monster.get_rank().get_growths();
                for (const monster_status& one : monster.get_statuses()) {
                    statuses.at(place_of(one.get_kind())) = one;
                    counters.at(place_of(one.get_kind())) = status_counter(one.get_threshold(), one.get_drain_frames(), one.get_drain(), one.get_growth(), growths);
                }
                if (const std::optional<monster_poison>& poison = monster.get_poison(); poison && poison->get_threshold() > 0 && poison->get_length() > 1) {
                    poison_counter = status_counter(poison->get_threshold(), poison->get_drain_frames(), poison->get_drain(), poison->get_growth(), growths);
                    // the first tick comes at once
                    poison_rate = ((poison->get_length() - 2) / poison->get_tick_frames() + 1) * poison->get_tick_damage() / poison->get_length();
                }
                end = health > 0 ? std::max(static_cast<double>(monster.get_rank().get_quest_frames()), fight_frames) : fight_frames;
            }

            [[nodiscard]] course_result run() {
                for (int step = 0; now < end - noise; step++) {
                    if (step == most_steps) {
                        throw std::runtime_error("the fight has no end");
                    }
                    const bool sleeps = lying == status_kind::sleep;
                    const pace& how = current();
                    pass(how, next_event(how, sleeps), sleeps);
                    happen(how.damage);
                }
                std::vector<course_share> out;
                for (const auto& [key, share] : shares) {
                    out.push_back(share);
                }
                return {now, std::move(out), damage, of_poison, sleep_hits, counts, enraged_frames / now, slain + (health > 0 ? lost / health : 0)};
            }
        };
    }

    course_result fight_course(const target& monster, const target_choice& choice, const std::span<const option_rates> rates, const strong_hit& strongest, const status_rules& rules) {
        if (rates.size() != choice.get_options().size()) {
            throw std::invalid_argument("every option of the choice needs its rates");
        }
        return course(monster, choice, rates, strongest, rules).run();
    }
} // user_data
