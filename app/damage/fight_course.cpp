#include "fight_course.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <optional>
#include <set>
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
            double plain = 0; // in a frame before the rank takes its part, without what the doses are worth
            double working = 0; // the part of the time with something to hit
            double lost = 0; // the part that goes to the attacks of the monster
        };

        // a status the hunter builds up on purpose
        struct loading {
            std::size_t load;
            double from; // after the setup
            double dose; // in a frame of shooting, so that the last shot reaches the threshold
        };

        class course {
        private:
            // everything a pace depends on
            using pace_key = std::tuple<bool, bool, std::optional<status_kind>, std::optional<std::size_t>, std::array<int, status_count + 1>>;

            const target& monster; // both outlive the course
            const target_choice& choice;
            std::span<const option_rates> rates;
            strong_hit strongest;
            status_rules rules;
            const status_loads& stock;
            int most_came; // what builds up a status is worth more than its damage until so many came
            int came = 0; // the poison too
            std::vector<double> left; // of the supplies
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
            std::optional<loading> loaded;

            std::map<std::tuple<std::size_t, fight_phase, bool, std::optional<std::size_t>>, course_share> shares;
            double damage = 0;
            double of_poison = 0;
            double sleep_hits = 0;
            std::array<int, status_count> counts{};
            double enraged_frames = 0;
            double lost_frames = 0;
            int slain = 0;

            static std::size_t place_of(const status_kind kind) {
                return static_cast<std::size_t>(kind);
            }

            [[nodiscard]] bool is_enraged() const {
                return enraged_until > now;
            }

            [[nodiscard]] bool is_building() const {
                return came < most_came;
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

            [[nodiscard]] chosen_shares chosen(const fight_phase phase, const std::vector<double>& worth, const std::span<const option_rates> rates) const {
                // the health of the parts goes down as the one of the monster
                const double defence = is_enraged() ? monster.get_rage()->get_defence() : 1;
                std::vector<double> to_parts;
                for (const option_rates& one : rates) {
                    to_parts.push_back(phase == fight_phase::calm || phase == fight_phase::rage ? one.to_part * defence : 0);
                }
                return choice.best(phase, worth, to_parts);
            }

            // what a status is worth before the rank takes its part, against what the hunter does without it
            [[nodiscard]] double worth_of(const status_kind kind, const double rate) const {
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
                    more = status->get_length() * (chosen(phase_of(kind), worth, rates).get_rate() - rate);
                }
                return std::max(more, 0.0);
            }

            [[nodiscard]] double woken() const {
                return strongest.raw * rules.asleep + strongest.other;
            }

            [[nodiscard]] double waking_frames() const {
                return rules.sleep_wait + strongest.frames;
            }

            // plain is what the hunter does without a load
            [[nodiscard]] pace paced(const std::span<const option_rates> rates, const std::optional<double> plain) const {
                pace out;
                out.taken = taken();
                out.raised = lying ? raised_by(*lying) : 1;
                std::vector<double> worth;
                const double of_dose = poison_counter.is_immune() ? 0 : poison_rate * monster.get_poison()->get_length() / (out.taken * poison_counter.get_threshold());
                for (const option_rates& one : rates) {
                    // it cannot be poisoned more than all the time
                    worth.push_back(one.raw * out.raised + one.other + (is_building() ? std::min(poison_counter.kept_of(one.poison) * of_dose, poison_rate / out.taken) : 0));
                }
                if (!lying && is_building()) {
                    const double rate = plain ? *plain : chosen(phase(), worth, rates).get_rate();
                    for (std::size_t kind = 0; kind < status_count; kind++) {
                        if (!statuses.at(kind) || std::ranges::none_of(rates, [&](const option_rates& one) { return one.doses.at(kind).value > 0; })) {
                            continue;
                        }
                        const double more = worth_of(static_cast<status_kind>(kind), rate) / counters.at(kind).get_threshold();
                        for (std::size_t option = 0; option < rates.size(); option++) {
                            worth.at(option) += counters.at(kind).kept_of(rates[option].doses.at(kind)) * more;
                        }
                    }
                }
                const chosen_shares best = chosen(phase(), worth, rates);
                out.shares = best.get_shares();
                out.lost = best.get_lost();
                std::array<double, status_count + 1> values{};
                std::array<double, status_count + 1> hits{};
                for (std::size_t option = 0; option < rates.size(); option++) {
                    const double share = out.shares.at(option);
                    const option_rates& one = rates[option];
                    out.plain += share * (one.raw * out.raised + one.other);
                    out.working += share;
                    for (std::size_t kind = 0; kind <= status_count; kind++) {
                        const dose_rate& doses = kind < status_count ? one.doses.at(kind) : one.poison;
                        values.at(kind) += share * doses.value;
                        hits.at(kind) += share > 0 && doses.gap > 0 ? share / doses.gap : 0;
                    }
                }
                out.damage = out.plain * out.taken;
                const auto kept = [&](const status_counter& counter, const std::size_t kind) { return counter.kept_of({values.at(kind), hits.at(kind) > 0 ? 1 / hits.at(kind) : 0}); };
                for (std::size_t kind = 0; kind < status_count; kind++) {
                    out.doses.at(kind) = kept(counters.at(kind), kind);
                }
                out.poison = kept(poison_counter, status_count);
                return out;
            }

            [[nodiscard]] const pace& pace_with(const std::optional<std::size_t> load) {
                pace_key key(is_enraged(), is_building(), lying, load, {});
                for (std::size_t kind = 0; kind < status_count; kind++) {
                    std::get<4>(key).at(kind) = counters.at(kind).get_growths();
                }
                std::get<4>(key).at(status_count) = poison_counter.get_growths();
                if (const auto found = paces.find(key); found != paces.end()) {
                    return found->second;
                }
                const pace how = load ? paced(stock.loads.at(*load).rates, pace_with(std::nullopt).plain) : paced(rates, std::nullopt);
                return paces.emplace(key, how).first->second;
            }

            [[nodiscard]] const pace& current() {
                return pace_with(loaded ? std::optional(loaded->load) : std::nullopt);
            }

            // the monster sleeps or the hunter gets ready
            [[nodiscard]] bool is_quiet() const {
                return lying == status_kind::sleep || (loaded && now < loaded->from - noise);
            }

            [[nodiscard]] bool can_load(const status_load& one) const {
                return one.kind ? statuses.at(place_of(*one.kind)).has_value() : !poison_counter.is_immune() && !is_poisoned();
            }

            // Begins to build up what gains the most until the time or the monster is gone, nothing when the usual attacks do more.
            void load_what_pays() {
                if (lying || loaded || stock.loads.empty()) {
                    return;
                }
                const pace& usual = pace_with(std::nullopt);
                const double remaining = std::min(end - now, health > 0 ? frames_until(health - lost, usual.damage) : never);
                double most = noise;
                for (std::size_t load = 0; load < stock.loads.size(); load++) {
                    const status_load& one = stock.loads[load];
                    if (!can_load(one)) {
                        continue;
                    }
                    const pace& how = pace_with(load);
                    const double dose = one.kind ? how.doses.at(place_of(*one.kind)) : how.poison;
                    const double shots = how.working / one.frames;
                    if (dose <= 0) {
                        continue;
                    }
                    const double missing = (one.kind ? counters.at(place_of(*one.kind)) : poison_counter).get_left();
                    const double count = std::ceil(missing / (dose / shots) - noise);
                    if (count < 1 || count > left.at(one.supply) + noise) {
                        continue;
                    }
                    const double frames = count / shots;
                    const double length = !one.kind ? monster.get_poison()->get_length() : one.kind == status_kind::sleep ? waking_frames() : statuses.at(place_of(*one.kind))->get_length();
                    const double gain = one.kind ? worth_of(*one.kind, usual.plain) * usual.taken : poison_rate * length;
                    const double used = std::clamp((remaining - one.setup - frames) / length, 0.0, 1.0);
                    if (const double more = gain * used + frames * (how.damage - usual.damage) - one.setup * usual.damage; more > most) {
                        most = more;
                        loaded = loading{load, now + one.setup, missing / (frames * how.working)};
                    }
                }
            }

            // of the health that is gone, by the steps of monster_rage
            [[nodiscard]] std::size_t step() const {
                return health > 0 && lost > noise ? 1 + static_cast<std::size_t>((lost + noise) / health * monster_rage::steps) : 0;
            }

            [[nodiscard]] double frames_until(const double amount, const double rate) const {
                return rate > 0 ? std::max(amount, 0.0) / rate : never;
            }

            // in a frame, a load has its own that grows with the shots
            [[nodiscard]] double dose_of(const pace& how, const std::optional<status_kind> kind) const {
                if (loaded) {
                    return stock.loads[loaded->load].kind == kind ? loaded->dose * how.working : 0;
                }
                return kind ? how.doses.at(place_of(*kind)) : how.poison;
            }

            [[nodiscard]] double next_event(const pace& how, const bool quiet) const {
                const double hits = quiet ? 0 : how.damage;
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
                else if (!quiet) {
                    at_most(frames_until(poison_counter.get_left(), dose_of(how, std::nullopt)));
                }
                if (lying) {
                    at_most(lying_until - now);
                }
                if (loaded && now < loaded->from - noise) {
                    at_most(loaded->from - now);
                }
                for (std::size_t kind = 0; kind < status_count && !quiet; kind++) {
                    if (statuses.at(kind) && lying != static_cast<status_kind>(kind)) {
                        at_most(frames_until(counters.at(kind).get_left(), dose_of(how, static_cast<status_kind>(kind))));
                    }
                }
                return std::max(out, 0.0);
            }

            void pass(const pace& how, const double frames, const bool quiet) {
                if (is_enraged()) {
                    enraged_frames += frames;
                }
                if (is_poisoned()) {
                    of_poison += poison_rate * frames;
                    damage += poison_rate * frames;
                    lost += poison_rate * frames;
                }
                if (!quiet) {
                    const std::optional<std::size_t> load = loaded ? std::optional(loaded->load) : std::nullopt;
                    if (load) {
                        double& supply = left.at(stock.loads[*load].supply);
                        supply = std::max(supply - how.working / stock.loads[*load].frames * frames, 0.0);
                    }
                    for (std::size_t option = 0; option < how.shares.size(); option++) {
                        if (how.shares.at(option) > 0) {
                            course_share& share = shares.try_emplace({option, phase(), is_enraged(), load}, course_share{option, phase(), is_enraged(), 0, how.raised, how.taken, load}).first->second;
                            share.frames += how.shares.at(option) * frames;
                        }
                    }
                    lost_frames += how.lost * frames;
                    strike(how.damage * frames);
                    const double poison = dose_of(how, std::nullopt) * frames;
                    is_poisoned() ? poison_counter.give_below(poison) : poison_counter.give(poison);
                    for (std::size_t kind = 0; kind < status_count; kind++) {
                        if (lying != static_cast<status_kind>(kind)) {
                            counters.at(kind).give(dose_of(how, static_cast<status_kind>(kind)) * frames);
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
                loaded.reset();
                counters.at(place_of(kind)).empty();
                counts.at(place_of(kind))++;
                came++;
                lying = kind;
                if (kind != status_kind::sleep) {
                    lying_until = now + statuses.at(place_of(kind))->get_length();
                    return;
                }
                // the next hit wakes it, the strongest one only when the wait pays
                // no more than it has left
                const double hit = std::min(woken() * taken(), health > 0 ? health - lost : never);
                const bool pays = hit > waking_rate * waking_frames() && now + waking_frames() <= end;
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
                loaded.reset();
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
                    // more than it had does not count, only the hit that wakes it can do that
                    const double over = std::max(lost - health, 0.0);
                    damage -= over;
                    sleep_hits -= std::min(over, sleep_hits);
                    if (slain == 0) {
                        end = std::max(now, fight_frames);
                    }
                    begin_again();
                    return;
                }
                if (!poison_counter.is_immune() && !is_poisoned() && poison_counter.get_left() <= noise) {
                    if (loaded && !stock.loads[loaded->load].kind) {
                        loaded.reset();
                    }
                    poison_counter.empty();
                    came++;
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
            course(const target& monster, const target_choice& choice, const std::span<const option_rates> rates, const strong_hit& strongest, const status_rules& rules, const status_loads& stock,
                   const int most_came)
                : monster(monster), choice(choice), rates(rates), strongest(strongest), rules(rules), stock(stock), most_came(most_came), left(stock.supplies.begin(), stock.supplies.end()), health(monster.get_rank().get_health()) {
                const int growths = monster.get_rank().get_growths();
                for (const monster_status& one : monster.get_statuses()) {
                    statuses.at(place_of(one.get_kind())) = one;
                    counters.at(place_of(one.get_kind())) = status_counter(one.get_threshold(), one.get_drain_frames(), one.get_drain(), one.get_growth(), growths);
                }
                if (const std::optional<monster_poison>& poison = monster.get_poison(); poison && poison->get_threshold() > 0 && poison->get_rate() > 0) {
                    poison_counter = status_counter(poison->get_threshold(), poison->get_drain_frames(), poison->get_drain(), poison->get_growth(), growths);
                    poison_rate = poison->get_rate();
                }
                end = health > 0 ? std::max(static_cast<double>(monster.get_rank().get_quest_frames()), fight_frames) : fight_frames;
            }

            [[nodiscard]] int get_came() const {
                return came;
            }

            [[nodiscard]] course_result run() {
                for (int step = 0; now < end - noise; step++) {
                    if (step == most_steps) {
                        throw std::runtime_error("the fight has no end");
                    }
                    load_what_pays();
                    const bool quiet = is_quiet();
                    const pace& how = current();
                    pass(how, next_event(how, quiet), quiet);
                    happen(how.damage);
                }
                std::vector<course_share> out;
                for (const auto& [key, share] : shares) {
                    out.push_back(share);
                }
                return {now, std::move(out), damage, of_poison, sleep_hits, counts, enraged_frames / now, slain + (health > 0 ? lost / health : 0), lost_frames / now};
            }
        };
    }

    status_rules rules_of(const move_book& book) {
        return {book.get("status.raised"), book.get("status.asleep"), book.get("status.sleep_wait")};
    }

    course_result fight_course(const target& monster, const target_choice& choice, const std::span<const option_rates> rates, const strong_hit& strongest, const status_rules& rules,
                               const status_loads& loads) {
        if (rates.size() != choice.get_options().size() || std::ranges::any_of(loads.loads, [&](const status_load& one) { return one.rates.size() != rates.size(); })) {
            throw std::invalid_argument("every option of the choice needs its rates");
        }
        const auto rate = [](const course_result& one) { return one.get_damage() / one.get_frames(); };
        course all(monster, choice, rates, strongest, rules, loads, std::numeric_limits<int>::max());
        course_result best = all.run();
        // one that never comes, or once too often, was worth nothing
        if (std::ranges::any_of(rates, [](const option_rates& one) { return one.poison.value > 0 || std::ranges::any_of(one.doses, [](const dose_rate& dose) { return dose.value > 0; }); })) {
            for (const int most : std::set{0, all.get_came()}) {
                if (course_result found = course(monster, choice, rates, strongest, rules, loads, most).run(); rate(found) > rate(best)) {
                    best = std::move(found);
                }
            }
        }
        return best;
    }
} // user_data
