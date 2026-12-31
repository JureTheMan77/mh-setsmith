#include "monster_motion.h"

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <numeric>
#include <optional>
#include <ranges>
#include <set>
#include <stdexcept>
#include <stop_token>
#include <thread>
#include <tuple>
#include <utility>

#include "attack_contacts.h"
#include "body_reader.h"
#include "monster_fight.h"

namespace {
    constexpr int parts = 7;

    // a usual fight and one in rage: five minutes each in four pieces, because one fight goes differently from the next
    constexpr std::uint32_t pieces = 4;
    // The attacks aim at the hunter, so for them it stands beside another part in each piece. One that shoots is attacked in the same way whatever part it aims at.
    constexpr std::uint32_t beside_pieces = parts;
    constexpr std::uint32_t far_pieces = 4;
    constexpr std::uint32_t most_pieces = beside_pieces;

    // where the hunter goes
    enum class stand { after_the_monster, beside_a_part, far_away };

    constexpr int looks = 40; // in a piece
    constexpr int between_looks = 60;
    constexpr int longest_wait = 3000;

    constexpr double far_away = 900;
    constexpr double beside = 100; // as near to a part as a swing needs
    constexpr double in_reach = 200;

    // a reaction: the second one of a part and the third one if it still comes
    constexpr int reactions = 3;
    constexpr int warm_up = 400; // some start with a roar that nothing stops
    constexpr int tries = 3;
    constexpr int most_fights = 6; // for a reaction or a status
    constexpr int between_reaction_looks = 10;
    constexpr int longest_reaction = 600;

    // a status: twice from its begin to its end
    constexpr int status_pieces = 2;
    constexpr int longest_begin = 300; // from the hit, a flying monster falls first
    constexpr int longest_status = 7000;

    constexpr std::uint32_t health_table = 0x09BB3DD4;
    constexpr std::uint32_t kind_record = 0x1D0;

    void add_to(std::vector<game::body_stance>& stances, const game::body_stance& now) {
        const auto same = std::ranges::find_if(stances, [&](const game::body_stance& one) { return one.near == now.near && one.low == now.low; });
        if (same == stances.end()) {
            stances.push_back(now);
        }
        else {
            same->frames += now.frames;
        }
    }

    void add_to(std::vector<game::body_stance>& stances, const game::monster_pose& pose, const int frames) {
        game::body_stance now{frames, pose.near, {}};
        for (std::size_t part = 0; part < parts; part++) {
            const std::optional<game::part_height>& there = pose.parts.at(part);
            now.low.at(part) = there && there->high > 0 ? static_cast<int>(std::lround(there->low)) : game::out_of_reach;
        }
        add_to(stances, now);
    }

    struct seen_fight {
        std::vector<game::body_stance> stances;
        std::vector<game::counted_fight> contacts;
        bool beside_part = false; // whether the monster has the part of the piece
        std::vector<std::vector<game::body_sphere>> bodies{};
    };

    struct seen_status {
        int length;
        double raised;
        std::vector<game::body_stance> stances;
    };

    // one piece of work, it gives up when it is asked to stop
    class watcher {
    public:
        // the fight takes the place with the number, or the next one where the monster cares for the hunter
        watcher(const game::code_modules& modules, const game::monster_source& source, const int kind, const std::uint32_t number, const bool hard, const stand hunter, const bool flat, const std::uint32_t first_seed, const std::stop_token& stop) : modules(modules), source(source), kind(kind), number(number), hard(hard), hunter(hunter), flat(flat), first_seed(first_seed), stop(stop) {
            start_fight();
        }

        // whether the monster has asked if the quest is hard
        [[nodiscard]] bool minds_the_quest() const {
            return minds;
        }

        // In rage only the looks count when the monster is still angry, with the roar at its begin.
        [[nodiscard]] seen_fight usual(const bool angry) {
            seen_fight out;
            int waited = 0;
            for (int seen = 0; seen < looks; ) {
                if (!is_counted(angry, waited)) {
                    continue;
                }
                const game::monster_pose pose = fight->look_after(between_looks);
                if (!fight->is_here() || !fight->is_fighting() || fight->is_angry() != angry) {
                    continue;
                }
                add_to(out.stances, pose, between_looks);
                out.bodies.push_back(fight->body());
                seen++;
            }
            minds |= fight->minds_the_quest();
            return out;
        }

        // what reaches the hunter in the same time
        [[nodiscard]] seen_fight attacked(const bool angry) {
            seen_fight out;
            game::contact_counter counter;
            std::optional<int> action; // the hunter takes its place when the monster begins one
            int waited = 0;
            for (int seen = 0; seen < looks * between_looks; ) {
                const int before = fights;
                if (!is_counted(angry, waited)) {
                    action.reset();
                    fight->send_hunter(std::nullopt);
                    if (fights != before) {
                        out.contacts.push_back(std::exchange(counter, {}).finish());
                    }
                    continue;
                }
                fight->step_in_full();
                if (!fight->is_settled()) {
                    continue;
                }
                if (action != fight->get_action()) {
                    action = fight->get_action();
                    if (hunter == stand::beside_a_part) {
                        const std::optional<game::part_place> there = game::spot_beside(fight->places(), static_cast<int>(number), beside);
                        out.beside_part |= there.has_value();
                        fight->send_hunter(there);
                    }
                }
                counter.add(fight->attacks(), fight->get_hunter());
                seen++;
            }
            out.contacts.push_back(counter.finish());
            minds |= fight->minds_the_quest();
            return out;
        }

        [[nodiscard]] std::optional<game::part_break> broken(const int part, const int health) {
            if (part >= fight->get_part_count() || health <= 0) {
                return std::nullopt;
            }
            return in_some_fight([&] { return broken_now(part, health); });
        }

        // none when it never takes hold
        [[nodiscard]] std::optional<seen_status> stopped(const game::status which) {
            return in_some_fight([&] { return stopped_now(which); });
        }

    private:
        void check_stop() const {
            if (stop.stop_requested()) {
                throw game::reading_stopped();
            }
        }

        // In one fight a digging monster may take nothing.
        template<typename watched>
        [[nodiscard]] auto in_some_fight(const watched& watch) -> decltype(watch()) {
            for (int one = 0; one < most_fights; one++) {
                if (one > 0) {
                    start_fight();
                }
                if (auto out = watch()) {
                    return out;
                }
            }
            return std::nullopt;
        }

        [[nodiscard]] std::optional<seen_status> stopped_now(const game::status which) {
            for (int frame = 0; frame < warm_up; frame++) {
                fight->step();
            }
            for (int attempt = 0; attempt < tries; attempt++) {
                // one that never lands takes it in the air
                for (int waited = 0; waited < longest_wait && !(fight->can_be_broken() && fight->is_on_the_ground()); waited++) {
                    check_stop();
                    fight->step();
                }
                fight->give_status(which);
                for (int waited = 0; waited < longest_begin && !fight->is_in_status(which); waited++) {
                    fight->step();
                }
                if (!fight->is_in_status(which)) {
                    continue;
                }
                seen_status out{};
                int raised = 0;
                for (; fight->is_in_status(which) && out.length < longest_status; out.length++) {
                    check_stop();
                    const int in_look = out.length % between_looks;
                    raised += fight->is_raised() ? 1 : 0;
                    in_look >= between_looks - game::frames_to_settle - 1 ? fight->step_in_full() : fight->step();
                    if (in_look == between_looks - 1) {
                        add_to(out.stances, fight->pose(), between_looks);
                    }
                }
                out.raised = static_cast<double>(raised) / out.length;
                return out;
            }
            return std::nullopt;
        }

        // Whether the monster fights in the wanted mood now, else the fight goes on by a frame or begins again when it is over.
        [[nodiscard]] bool is_counted(const bool angry, int& waited) {
            check_stop();
            if (angry) {
                fight->enrage();
            }
            if (!fight->is_here() || waited > longest_wait) {
                waited = 0;
                start_fight();
                return false;
            }
            if (!fight->is_fighting() || fight->is_angry() != angry) {
                waited++;
                fight->step();
                return false;
            }
            waited = 0;
            return true;
        }

        void start_fight() {
            for (const std::size_t last = tried + 2 * source.places.size(); tried < last; tried++) {
                minds |= fight && fight->minds_the_quest();
                // no other piece may get the same seed, it would see the same fight
                const auto seed = static_cast<std::uint32_t>(first_seed + number + most_pieces * tried);
                const game::monster_place& place = source.places.at((number + tried) % source.places.size());
                const auto ground = source.grounds.find(place.area);
                fights++;
                fight = std::make_unique<game::monster_fight>(modules, source.files, game::fight_setup{kind, place, seed, hard, flat || ground == source.grounds.end() ? nullptr : &ground->second, hunter == stand::far_away ? far_away : in_reach});
                for (int waited = 0; waited < longest_wait; waited++) {
                    check_stop();
                    if (fight->is_fighting()) {
                        tried++;
                        return;
                    }
                    fight->step();
                }
            }
            throw std::runtime_error(std::format("Monster {} does not fight the hunter", kind));
        }

        [[nodiscard]] std::optional<game::part_break> broken_now(const int part, const int health) {
            for (int frame = 0; frame < warm_up; frame++) {
                fight->step();
            }
            game::part_break out{part, health, 0, {}};
            int seen = 0;
            for (int reaction = 0; reaction < reactions; reaction++) {
                if (!start_reaction(part)) {
                    // Shogun Ceanataur leaves for a new shell after the second one
                    if (seen > 0 && !fight->is_here()) {
                        break;
                    }
                    return std::nullopt;
                }
                int length = 0;
                for (; fight->is_reacting() && length < longest_reaction; length++) {
                    check_stop();
                    if (reaction > 0 && length % between_reaction_looks == 0) {
                        add_to(out.stances, fight->pose(), between_reaction_looks);
                    }
                    fight->step_in_full();
                }
                if (reaction > 0) {
                    out.frames += length;
                    seen++;
                }
            }
            out.frames /= seen;
            return out;
        }

        // The skeleton has to move for a while before the first pose of the reaction, so the hit comes after that.
        [[nodiscard]] bool start_reaction(const int part) {
            bool landed = false;
            int settled = 0;
            for (int waited = 0; waited < longest_wait && fight->is_here(); waited++) {
                check_stop();
                landed |= fight->is_on_the_ground();
                if (!fight->can_be_broken() || !(fight->is_on_the_ground() || never_lands) || unbroken.contains(fight->get_action())) {
                    settled = 0;
                    fight->step();
                }
                else if (settled <= game::frames_to_settle) {
                    settled++;
                    fight->step_in_full();
                }
                else {
                    const int action = fight->get_action();
                    fight->break_part(part);
                    fight->step_in_full();
                    if (fight->is_reacting()) {
                        return true;
                    }
                    unbroken.insert(action);
                }
            }
            never_lands = !landed;
            return false;
        }

        const game::code_modules& modules;
        const game::monster_source& source;
        int kind;
        std::uint32_t number;
        bool hard;
        stand hunter;
        bool flat; // a monster lies on the same ground everywhere
        std::uint32_t first_seed;
        const std::stop_token& stop;
        std::unique_ptr<game::monster_fight> fight;
        int fights = 0; // so far
        std::size_t tried = 0;
        bool minds = false;
        std::set<int> unbroken; // the actions that go on after a hit, like digging
        bool never_lands = false; // in the last fight, so it reacts in the air
    };

    // where a piece of work goes
    struct job {
        std::size_t monster;
        std::optional<int> part; // whose reaction it is
        std::optional<std::size_t> status; // of the monster
        bool angry;
        std::uint32_t number; // of the piece
        stand hunter = stand::after_the_monster;
        seen_fight fight{};
        seen_fight hard_fight{}; // the same one when the monster does not mind the quest
        std::optional<game::part_break> reaction{};
        std::optional<seen_status> stop{};
    };

    // the damage of its whole health builds up its anger
    bool gets_angry(const game::monster& one) {
        if (!one.rage) {
            return false;
        }
        const double factors = std::accumulate(one.rage->factors.begin() + 1, one.rage->factors.end(), 0.0) / static_cast<double>(one.rage->factors.size() - 1);
        return std::ranges::any_of(one.ranks, [&](const game::monster_rank& rank) { return rank.health * factors >= one.rage->threshold; });
    }

    // the threads take the jobs in turn, the caller waits and reports
    void work_off(std::vector<job>& jobs, const game::motion_watch& watch, const std::function<void(job&, const std::stop_token&)>& work) {
        std::mutex guard;
        std::condition_variable changed;
        std::size_t next = 0;
        std::size_t done = 0;
        std::size_t running = 0;
        std::exception_ptr error;
        std::stop_source stop;
        const std::stop_callback pass_on(watch.stop, [&stop] { stop.request_stop(); });

        const auto run = [&] {
            if (watch.thread_started) {
                watch.thread_started();
            }
            const std::stop_token token = stop.get_token();
            while (true) {
                job* mine;
                {
                    const std::scoped_lock lock(guard);
                    if (next == jobs.size() || token.stop_requested()) {
                        running--;
                        changed.notify_all();
                        return;
                    }
                    mine = &jobs.at(next++);
                }
                try {
                    work(*mine, token);
                }
                catch (...) {
                    const std::scoped_lock lock(guard);
                    // the others stop because of the first one, theirs is no news
                    if (!stop.stop_requested()) {
                        error = std::current_exception();
                        stop.request_stop();
                    }
                    continue;
                }
                const std::scoped_lock lock(guard);
                done++;
                changed.notify_all();
            }
        };

        const std::size_t wanted = watch.threads > 0 ? watch.threads : std::max(1U, std::thread::hardware_concurrency());
        std::vector<std::jthread> workers;
        running = std::min(wanted, jobs.size());
        for (std::size_t number = running; number > 0; number--) {
            workers.emplace_back(run);
        }
        // also when the caller throws while it is told how far this is
        const std::unique_ptr<std::stop_source, decltype([](std::stop_source* source) { source->request_stop(); })> at_the_end(&stop);
        std::unique_lock lock(guard);
        for (std::size_t reported = 0; running > 0 || reported != done; ) {
            changed.wait(lock, [&] { return running == 0 || done != reported; });
            if (done != reported) {
                reported = done;
                if (watch.progress) {
                    lock.unlock();
                    watch.progress(static_cast<int>(reported), static_cast<int>(jobs.size()));
                    lock.lock();
                }
            }
        }
        if (error) {
            std::rethrow_exception(error);
        }
        if (stop.stop_requested()) {
            throw game::reading_stopped();
        }
    }
}

void game::read_motion(const code_modules& modules, const std::vector<monster_source>& sources, std::vector<monster>& monsters, const motion_watch& watch) {
    std::vector<job> jobs;
    for (std::size_t number = 0; number < monsters.size(); number++) {
        for (const auto& [hunter, count] : {std::pair{stand::after_the_monster, pieces}, std::pair{stand::beside_a_part, beside_pieces}, std::pair{stand::far_away, far_pieces}}) {
            for (std::uint32_t piece = 0; piece < count; piece++) {
                jobs.push_back({number, std::nullopt, std::nullopt, false, piece, hunter});
                if (gets_angry(monsters.at(number))) {
                    jobs.push_back({number, std::nullopt, std::nullopt, true, piece, hunter});
                }
            }
        }
        for (std::size_t status = 0; status < monsters.at(number).statuses.size(); status++) {
            for (std::uint32_t piece = 0; piece < status_pieces; piece++) {
                jobs.push_back({number, std::nullopt, status, false, piece});
            }
        }
        // nothing wears down a health that no sphere counts for
        for (const int part : read_sphere_records(modules.task, sources.at(number).files, monsters.at(number).kind) | std::views::transform(&sphere_record::counted) | std::ranges::to<std::set>()) {
            jobs.push_back({number, part, std::nullopt, false, 0});
        }
    }
    work_off(jobs, watch, [&](job& mine, const std::stop_token& stop) {
        const int kind = monsters.at(mine.monster).kind;
        watcher one(modules, sources.at(mine.monster), kind, mine.number, false, mine.hunter, mine.part || mine.status, watch.seed, stop);
        if (mine.part) {
            mine.reaction = one.broken(*mine.part, part_health(modules.task, kind, *mine.part));
        }
        else if (mine.status) {
            const status which = monsters.at(mine.monster).statuses.at(*mine.status).kind;
            mine.stop = one.stopped(which);
            if (!mine.stop) {
                throw std::runtime_error(std::format("Nothing stops monster {} with status {}", kind, std::to_underlying(which)));
            }
        }
        else {
            const auto fought = [&](watcher& by) { return mine.hunter == stand::after_the_monster ? by.usual(mine.angry) : by.attacked(mine.angry); };
            mine.fight = fought(one);
            if (one.minds_the_quest()) {
                watcher hard(modules, sources.at(mine.monster), kind, mine.number, true, mine.hunter, false, watch.seed, stop);
                mine.hard_fight = fought(hard);
            }
            else {
                mine.hard_fight = mine.fight;
            }
        }
    });
    // of a monster, by hard, enraged and far, then by the part
    std::map<std::tuple<std::size_t, bool, bool, bool>, std::map<int, std::vector<counted_fight>>> counted;
    std::vector<std::set<int>> hittable(monsters.size());
    std::vector<std::vector<std::vector<body_sphere>>> bodies(monsters.size());
    for (job& one : jobs) {
        monster& to = monsters.at(one.monster);
        if (!one.angry) {
            std::ranges::move(one.fight.bodies, std::back_inserter(bodies.at(one.monster)));
        }
        for (const bool hard : {false, true}) {
            seen_fight& seen = hard ? one.hard_fight : one.fight;
            for (const body_stance& stance : seen.stances) {
                add_to(hard ? one.angry ? to.hard_angry_stances : to.hard_stances : one.angry ? to.angry_stances : to.stances, stance);
            }
            if (one.hunter != stand::after_the_monster) {
                const bool far = one.hunter == stand::far_away;
                const int part = far ? 0 : static_cast<int>(one.number);
                if (seen.beside_part) {
                    hittable.at(one.monster).insert(part);
                }
                std::ranges::move(seen.contacts, std::back_inserter(counted[{one.monster, hard, one.angry, far}][part]));
            }
        }
        if (one.stop) {
            monster_status& status = to.statuses.at(*one.status);
            status.length += one.stop->length;
            status.raised += one.stop->raised / status_pieces;
            for (const body_stance& stance : one.stop->stances) {
                add_to(status.stances, stance);
            }
        }
        if (one.reaction) {
            to.breaks.push_back(std::move(*one.reaction));
        }
    }
    for (std::size_t number = 0; number < monsters.size(); number++) {
        monster& to = monsters.at(number);
        for (const bool enraged : {false, true}) {
            const auto fought = [&](const bool hard) {
                std::vector<fight_contacts> out;
                for (const bool far : {false, true}) {
                    if (const auto found = counted.find({number, hard, enraged, far}); found != counted.end()) {
                        fight_contacts& all = out.emplace_back(hard, enraged, far, std::vector<attack_contact>());
                        for (const int part : hittable.at(number)) {
                            std::ranges::move(contacts_of(part, found->second.at(far ? 0 : part)), std::back_inserter(all.contacts));
                        }
                    }
                }
                return out;
            };
            std::vector<fight_contacts> usual = fought(false);
            std::vector<fight_contacts> hard = fought(true);
            std::vector<body_stance>& hard_stances = enraged ? to.hard_angry_stances : to.hard_stances;
            // the stances and the attacks of a fight are kept together
            const bool same = hard_stances == (enraged ? to.angry_stances : to.stances) && std::ranges::equal(usual, hard, {}, &fight_contacts::contacts, &fight_contacts::contacts);
            std::ranges::move(usual, std::back_inserter(to.contacts));
            if (same) {
                hard_stances.clear();
            }
            else {
                std::ranges::move(hard, std::back_inserter(to.contacts));
            }
        }
    }
    for (std::size_t number = 0; number < monsters.size(); number++) {
        monsters.at(number).body = most_usual(bodies.at(number));
    }
    for (monster& one : monsters) {
        for (monster_status& status : one.statuses) {
            status.length /= status_pieces;
        }
        one.fought = true;
    }
}

void game::lay_grounds(monster_source& source, const subfile_reader& files) {
    for (const monster_place& one : source.places) {
        source.grounds.emplace(one.area, read_ground(files, one.area));
    }
}

int game::part_health(const loaded_module& task, const int kind, const int part) {
    return task.s16(task.u32(health_table + kind_record * static_cast<std::uint32_t>(kind)) + 2 * static_cast<std::uint32_t>(part));
}
