#include "monster_fight.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <numeric>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "../util/bytes.h"

namespace {
    using allegrex::machine;

    // what the game calls to make a monster and to move it by a frame
    constexpr std::uint32_t make_monster = 0x09AADC28;
    constexpr std::uint32_t move_monster = 0x09ABFB20;
    constexpr std::uint32_t decide_to_flee = 0x09ACE870;
    constexpr std::uint32_t place_sphere = 0x09C32788;

    // the attacks: making their manager, their time and their way in a frame
    constexpr std::array<std::uint32_t, 2> make_attacks = {0x09B5DBB0, 0x09B5DD28};
    constexpr std::uint32_t age_attacks = 0x09B5E0A8;
    constexpr std::uint32_t move_attacks = 0x09B5DF38;

    // where a shape of an attack is, by what it hangs on
    constexpr std::uint32_t place_beside = 0x09C32940;
    constexpr std::uint32_t place_on_way = 0x09C32AB0;
    constexpr std::uint32_t skip_shapes = 0x09C33690;

    // the skeleton: placing the bones, their matrices, the scale
    constexpr std::array<std::uint32_t, 3> skeleton_functions = {0x0885FB4C, 0x0885FF54, 0x088640F0};

    // Memory of its own for what the game would have made before the fight. All of it starts as zeros.
    constexpr std::uint32_t model_file = 0x0A000000;
    constexpr std::uint32_t heap = 0x0A800000;
    constexpr std::uint32_t heap_end = 0x0B000000;
    constexpr std::uint32_t hunter = 0x0B000000;
    constexpr std::uint32_t manager = 0x0B010000;
    constexpr std::uint32_t description = 0x0B020000;
    constexpr std::uint32_t sphere_place = 0x0B030000;
    constexpr std::uint32_t attack_manager = 0x0B040000;
    constexpr std::uint32_t attack_memory = 0x0B080000;
    constexpr std::uint32_t save_data = 0x0B100000;
    constexpr std::uint32_t nothing_there = 0x0B300000;
    constexpr std::uint32_t stack = 0x0BF00000;

    // the ground of an area
    constexpr std::uint32_t area_map = 0x0B200000;
    constexpr std::uint32_t area_program = 0x0B210000;
    constexpr std::uint32_t area_programs = 0x0B220000;
    constexpr std::uint32_t area_mesh = 0x0B400000;
    constexpr std::uint32_t area_mesh_end = stack - 0x100000;
    constexpr std::uint32_t area_map_pointer = 0x09D14FE0;
    constexpr std::uint32_t area_programs_pointer = 0x09A4ADA0;
    constexpr std::uint32_t make_area_program = 0x09D5E000; // the first function of each of them
    constexpr std::uint32_t load_mesh = 0x09C336D8;
    constexpr std::uint32_t find_ground = 0x09C39D88;
    constexpr std::uint32_t keep_out_of_walls = 0x09C3C6D0;

    // A fireball of Rathian takes 0x250 bytes. The game shows a failed one only by its absence.
    constexpr std::uint32_t attack_length = 0x1000;
    constexpr std::uint32_t most_attacks = (save_data - attack_memory) / attack_length;

    // The managers of effects and sounds are not there. The game looks through their empty pointers, some of them are up to 16 MB long.
    constexpr std::uint32_t longest_manager = 0x01000000;

    // pointers the game keeps
    constexpr std::uint32_t save_data_pointer = 0x089C7508;
    constexpr std::uint32_t drawing_pointer = 0x08A5DD2C;
    constexpr std::uint32_t manager_pointer = 0x09C0D430;

    // fields of the save data
    constexpr std::uint32_t save_area = 0x6AF0E;
    constexpr std::uint32_t save_map = 0x6AF10;

    constexpr std::uint32_t map_of_programs = 0x284; // decides whether it is night
    constexpr std::uint32_t look_for_hunters = 0x09AC4E88;
    constexpr std::uint16_t no_room = 9999;

    // fields of the two managers
    constexpr std::uint32_t monster_list = 0x1220;
    constexpr std::uint32_t attack_heap = 0x5000;
    constexpr std::uint32_t first_attack = 0x502C;

    // fields of an attack and of its shapes
    constexpr std::uint32_t next_attack = 0x4;
    constexpr std::uint32_t attack_state = 0x14;
    constexpr std::uint32_t attack_number = 0x1A;
    constexpr std::uint32_t attack_might = 0x1E;
    constexpr std::uint32_t attack_kind = 0x1F;
    constexpr std::uint32_t attack_flags = 0x21;
    constexpr std::uint32_t attack_push = 0x24;
    constexpr std::uint32_t attack_shapes = 0x34;
    constexpr std::uint32_t attack_place = 0x40;
    constexpr std::uint32_t attack_place_before = 0x50;
    constexpr int waits = 1;
    constexpr int can_hit = 2;
    constexpr int only_guard_inc = 0xC0;
    constexpr std::uint32_t shape_length = 0x28;
    constexpr int shapes_skip = 0x7D; // the others hang on the bone with their number
    constexpr int shape_on_way = 0x7E;
    constexpr int shape_beside = 0x7F;
    constexpr int no_more_shapes = -1;
    constexpr int most_shapes = 200;

    // fields of a hunter and of a monster, the first ones are the same
    constexpr std::uint32_t used = 0x4;
    constexpr std::uint32_t list_number = 0x1E6;
    constexpr std::uint32_t position = 0x200;
    constexpr std::uint32_t position_before = 0x210;
    constexpr std::uint32_t heading = 0x1F4; // 65536 is a whole turn
    constexpr std::uint32_t size = 0x220;
    constexpr std::uint32_t middle = 0x260;
    constexpr std::uint32_t ground_kind = 0x290;
    constexpr std::uint32_t section = 0x292; // of the area, 0 is outside
    constexpr std::uint32_t area = 0x29A;
    constexpr std::uint32_t water_height = 0x2A0;
    constexpr std::uint32_t ground_height = 0x2CC;
    constexpr std::uint32_t health = 0x2E4;
    constexpr std::uint32_t full_health = 0x41E;

    constexpr std::uint32_t state = 0x280;
    constexpr std::uint32_t was_hit = 0x285;
    constexpr std::uint32_t hit_part = 0x286;
    constexpr std::uint32_t action_group = 0x298;
    constexpr std::uint32_t action_number = 0x299;
    constexpr std::uint32_t damage_factor = 0x384;
    constexpr std::uint32_t part_damage = 0x3B8; // s16 for every part
    constexpr std::uint32_t whole_damage = 0x3CA;
    constexpr std::uint32_t ground_flags = 0x410;
    constexpr std::uint32_t mood = 0x4B9;
    constexpr std::uint32_t part_count = 0x4C2;
    constexpr std::uint32_t sees_hunter = 0x513;
    constexpr std::uint32_t flight = 0x544;
    constexpr std::uint32_t part_health = 0x580; // s16 of every eight bytes
    constexpr std::uint32_t part_health_length = 8;

    constexpr std::uint32_t helplessness = 0x3CF; // 2 asleep, 3 and 4 paralysed
    constexpr std::uint32_t status_pending = 0x521;
    constexpr std::uint32_t statuses = 0x522; // bits
    constexpr std::uint32_t status_running = 0x523;
    constexpr std::uint32_t moods = 0x638;
    constexpr std::uint32_t angry = 0x20;
    constexpr std::uint32_t gets_angry = 0x400;

    // where a hit leaves its dose, the threshold and the bit
    struct status_fields {
        std::uint32_t dose;
        std::uint32_t threshold;
        int bit;
    };

    constexpr status_fields fields_of(const game::status which) {
        switch (which) {
            case game::status::paralysis: return {0x392, 0x456, 8};
            case game::status::stun: return {0x394, 0x566, 0x10};
            default: return {0x38C, 0x444, 2};
        }
    }

    // fields of the description of a monster in a quest
    constexpr std::uint32_t description_height = 0x24;
    constexpr std::uint32_t description_size = 0x30;
    constexpr std::uint32_t description_growth = 0x32;

    constexpr std::uint32_t kinds_of_ground = 0x60; // soft and under water
    constexpr std::uint32_t soft_ground = 0x40;
    constexpr std::uint32_t water = 0x20; // of any depth

    constexpr std::uint16_t main_section = 1;
    constexpr int on_the_ground = 0;
    constexpr int fights = 1;
    constexpr int calm_groups = 4; // the ones below are its own will
    constexpr int reaction = 4;
    constexpr int parts = 7; // of the resistances
    constexpr int healths = 8; // the ninth one only copies another
    constexpr int settled = 4; // Fatalis does not feel a hit in the first frames of an action

    // a hunter with the weapon away runs 18.4 units a frame, measured in the animation of the sprint
    constexpr double sprint = 18.4;
    constexpr double reach = 200;
    constexpr double first_distance = 1500;

    // the search for land
    constexpr int rings = 200;
    constexpr double ring_width = 100;
    constexpr int turns = 32;
    constexpr double above_ground = 20;
    constexpr double above_water = 900; // of the shores around it
    constexpr double highest_step = 150;
    constexpr double other_floor = 250;
    constexpr double no_step = 2;
    constexpr int time_to_go_round = 150;
    constexpr int hidden = 4; // under the ground or the water

    constexpr int asleep = 2;
    constexpr int worn_out = 3; // percent of its health

    constexpr std::uint64_t most_steps_to_make = 200'000'000;
    constexpr std::uint64_t most_steps_of_frame = 20'000'000;

    std::string_view part_of(const std::string& bytes, const std::uint32_t offset, const std::uint32_t length) {
        if (!bytes::fits(bytes, offset, length)) {
            throw std::runtime_error("The program of the game is cut off");
        }
        return std::string_view(bytes).substr(offset, length);
    }

    // the EBOOT is an ELF with one segment that holds something, the overlays are as they stand in the memory
    void load_eboot(machine& into, const std::string& bytes) {
        constexpr std::uint32_t program_header_at = 28;
        const std::uint32_t header = bytes::u32(bytes, program_header_at);
        into.load(bytes::u32(bytes, header + 8), part_of(bytes, bytes::u32(bytes, header + 4), bytes::u32(bytes, header + 16)));
    }

    void load_overlay(machine& into, const game::loaded_module& module) {
        into.load(module.get_address(), module.get_bytes());
    }

    // a function that gives a constant and does nothing
    machine::hook_function gives(const std::uint32_t value) {
        return [value](machine& game) { game.reg(2) = value; };
    }
}

game::monster_fight::monster_fight(const code_modules& modules, const monster_files& files, const fight_setup& setup) : spheres(read_sphere_records(modules.task, files, setup.kind)), free_memory(heap), random(setup.seed), first_area(static_cast<std::uint16_t>(setup.place.area)), distance(setup.distance), hard(setup.hard) {
    load_eboot(machine, modules.eboot.get_bytes());
    load_overlay(machine, modules.task);
    load_overlay(machine, modules.sub);
    if (files.overlay) {
        load_overlay(machine, *files.overlay);
    }
    if (files.model.size() > heap - model_file) {
        throw std::runtime_error(std::format("The model of monster {} is too big", setup.kind));
    }
    machine.load(model_file, files.model);
    machine.set_empty(longest_manager);
    replace_functions();

    machine.reg(29) = stack;
    machine.write<std::uint32_t>(save_data_pointer, save_data);
    machine.write<std::uint32_t>(drawing_pointer, nothing_there);
    machine.write<std::uint16_t>(save_data + save_area, first_area);
    machine.write<std::uint8_t>(save_data + save_map, static_cast<std::uint8_t>(setup.place.map));

    machine.write<std::uint32_t>(hunter + used, 1);
    machine.write<std::uint16_t>(hunter + section, main_section);
    machine.write<std::uint16_t>(hunter + area, first_area);
    machine.write<std::uint16_t>(hunter + health, 100);
    machine.write<std::uint16_t>(hunter + full_health, 100);

    machine.load(description, setup.place.record);
    if (setup.ground != nullptr) {
        lay_ground(*setup.ground);
    }
    else {
        machine.write<float>(description + description_height, 0);
    }
    machine.write<std::uint16_t>(description + description_size, 100);
    machine.write<std::uint16_t>(description + description_growth, 0xFFFF);
    for (const std::uint32_t function : make_attacks) {
        (void)machine.call(function, {attack_manager}, most_steps_to_make);
    }
    machine.write<std::uint32_t>(manager_pointer, manager);
    if (setup.alone) {
        send_hunter_away(setup.place.map);
    }
    monster = machine.call(make_monster, {manager, description}, most_steps_to_make);
    if (monster < heap || monster >= heap_end) {
        throw std::runtime_error(std::format("The game made no monster {}", setup.kind));
    }
    machine.write<std::uint32_t>(manager + monster_list + 4 * field<std::uint16_t>(list_number), monster);
    hunter_x = field<float>(position) + first_distance;
    hunter_z = field<float>(position + 8);
    if (real_ground && !land_hunter()) {
        throw std::runtime_error("The area has no land for the hunter");
    }
}

void game::monster_fight::send_hunter_away(const int map) {
    machine.write<std::uint32_t>(area_programs_pointer, area_programs);
    machine.write<std::uint32_t>(area_programs + map_of_programs, static_cast<std::uint32_t>(map));
    machine.write<std::uint16_t>(hunter + area, no_room);
    machine.write<std::uint16_t>(save_data + save_area, no_room);
    see_hunter(false);
}

void game::monster_fight::see_hunter(const bool seen) {
    looks_for_hunters = seen;
    machine.set_hook(look_for_hunters, seen);
}

void game::monster_fight::walk() {
    (void)machine.call(move_monster, {monster}, most_steps_of_frame);
}

void game::monster_fight::watch_choices() {
    choices.emplace(machine, [this] { return get_room(); });
}

void game::monster_fight::turn_choices(const route_chances& known) {
    choices.value().turn(known);
}

std::optional<game::way_choice> game::monster_fight::take_choice() {
    return choices.value().take();
}

void game::monster_fight::wear_out() {
    machine.write<std::int16_t>(monster + health, static_cast<std::int16_t>(std::max(1, field<std::int16_t>(full_health) * worn_out / 100)));
}

void game::monster_fight::feel_hit() {
    (void)machine.call(decide_to_flee, {monster}, most_steps_of_frame);
}

bool game::monster_fight::is_fleeing() const {
    return field<std::uint8_t>(flight) != 0;
}

int game::monster_fight::get_room() const {
    return field<std::uint16_t>(area);
}

double game::monster_fight::get_x() const {
    return field<float>(position);
}

double game::monster_fight::get_z() const {
    return field<float>(position + 8);
}

bool game::monster_fight::is_asleep() const {
    return field<std::uint8_t>(helplessness) == asleep;
}

void game::monster_fight::lay_ground(const area_ground& ground) {
    if (ground.mesh.size() > area_mesh_end - area_mesh) {
        throw std::runtime_error("The ground of the area is too big");
    }
    real_ground = true;
    machine.set_hook(find_ground, false);
    load_overlay(machine, ground.program);
    machine.write<std::uint32_t>(area_programs_pointer, area_programs);
    (void)machine.call(make_area_program, {area_program}, most_steps_to_make);
    machine.write<std::uint32_t>(area_programs, area_program);
    machine.load(area_mesh, ground.mesh);
    machine.write<std::uint32_t>(area_map_pointer, area_map);
    (void)machine.call(load_mesh, {area_map, area_mesh}, most_steps_to_make);
}

bool game::monster_fight::land_hunter() {
    machine.write<std::uint32_t>(hunter + ground_flags, 1);
    for (std::uint32_t axis = 0; axis < 3; axis++) {
        machine.write<float>(hunter + size + 4 * axis, 1);
    }
    // an area may have one ground above another, the one the monster stands on or the first above its water is meant
    (void)machine.call(find_ground, {area_map, monster, monster + position, monster + ground_kind, monster + ground_height, monster + water_height}, most_steps_of_frame);
    const bool swims = (field<std::uint32_t>(ground_flags) & water) != 0;
    const double from_x = field<float>(position);
    const double from_y = swims ? field<float>(water_height) + above_water : field<float>(ground_height) + above_ground;
    const double from_z = field<float>(position + 8);
    for (int ring = 0; ring < rings; ring++) {
        for (int turn = 0; turn < turns; turn++) {
            const double angle = 2 * std::numbers::pi * turn / turns;
            if (stands_at(from_x + ring_width * ring * std::cos(angle), from_y, from_z + ring_width * ring * std::sin(angle)) && (machine.read<std::uint32_t>(hunter + ground_flags) & water) == 0) {
                place_hunter();
                return true;
            }
        }
    }
    return false;
}

bool game::monster_fight::stands_at(const double x, const double y, const double z) {
    machine.write<float>(hunter + position, static_cast<float>(x));
    machine.write<float>(hunter + position + 4, static_cast<float>(y));
    machine.write<float>(hunter + position + 8, static_cast<float>(z));
    if (machine.call(find_ground, {area_map, hunter, hunter + position, hunter + ground_kind, hunter + ground_height, hunter + water_height}, most_steps_of_frame) != 1
        || machine.read<std::uint16_t>(hunter + section) == 0) {
        return false;
    }
    hunter_x = x;
    hunter_y = machine.read<float>(hunter + ground_height);
    hunter_z = z;
    return true;
}

// What the fight needs of the rest of the game: memory, the files, the ground, chance. What only draws or sounds does nothing.
void game::monster_fight::replace_functions() {
    replace_attack_memory();
    machine.hook(0x08859A64, [this](allegrex::machine& game) { // memory: heap, length
        if (game.reg(4) == attack_manager + attack_heap) {
            if (game.reg(5) > attack_length || free_attacks.empty()) {
                throw std::runtime_error("The attacks of the monster take more memory than they have");
            }
            game.reg(2) = free_attacks.back();
            free_attacks.pop_back();
            return;
        }
        const std::uint32_t start = (free_memory + 15) & ~15U;
        const std::uint32_t length = game.reg(5);
        if (length > heap_end - start) {
            throw std::runtime_error("The monster takes more memory than the game has");
        }
        game.reg(2) = start;
        free_memory = start + length;
    });
    machine.hook(0x088E127C, gives(model_file)); // the file of a kind
    machine.hook(0x088133D0, gives(0)); // a texture
    machine.hook(0x09C2E9C8, gives(0)); // a second model
    machine.hook(0x08883858, gives(0)); // a sound
    machine.hook(0x088DF804, [](allegrex::machine& game) { game.reg(2) = game.reg(5) == 0 ? hunter : 0; }); // a hunter by the number
    machine.hook(0x0884FA7C, gives(1)); // a flag of the quest: its opening scene is over
    machine.hook(0x09AD57A0, [this](allegrex::machine& game) { game.reg(2) = looks_for_hunters ? 1 : 0; }); // may it look for hunters here
    machine.hook(0x09AD3600, [this](allegrex::machine& game) { // a flag of the quest: the monsters fight harder
        asked_for_hard |= is_fighting(); // nearly all ask before
        game.reg(2) = hard ? 1 : 0;
    });
    machine.hook(look_for_hunters, [](allegrex::machine& game) { game.write<std::uint8_t>(game.reg(4) + sees_hunter, 1); });
    machine.hook(find_ground, [](allegrex::machine& game) { // the ground: flat, dry, all one area and soft, or the monsters of the desert could not dig themselves in
        const std::uint32_t flags = game.reg(5) + ground_flags;
        game.write<std::uint32_t>(flags, (game.read<std::uint32_t>(flags) & ~kinds_of_ground) | soft_ground);
        game.write<std::uint16_t>(game.reg(7), 0);
        game.write<std::uint16_t>(game.reg(7) + 2, main_section);
        game.write<float>(game.reg(8), 0);
        game.write<float>(game.reg(9), 0);
        game.reg(2) = 1;
    });
    machine.hook(0x0888FDCC, [this](allegrex::machine& game) { // chance
        random = random * 1103515245 + 12345;
        game.reg(2) = random >> 16;
    });
    for (const std::uint32_t function : skeleton_functions) {
        machine.hook(function, gives(1));
    }
}

// An attack lasts seconds, so its memory is used again.
void game::monster_fight::replace_attack_memory() {
    for (std::uint32_t number = 0; number < most_attacks; number++) {
        free_attacks.push_back(attack_memory + number * attack_length);
    }
    machine.hook(0x08859B60, [this](allegrex::machine& game) { // free memory: heap, start
        if (game.reg(4) == attack_manager + attack_heap && game.reg(5) != 0) {
            free_attacks.push_back(game.reg(5));
        }
    });
}

void game::monster_fight::set_skeleton(const bool on) {
    if (on == skeleton_on) {
        return;
    }
    skeleton_on = on;
    for (const std::uint32_t function : skeleton_functions) {
        machine.set_hook(function, !on);
    }
}

void game::monster_fight::run_after_monster() {
    const double old_x = hunter_x;
    const double old_z = hunter_z;
    const double x = (goal ? goal->x : field<float>(position)) - hunter_x;
    const double z = (goal ? goal->z : field<float>(position + 8)) - hunter_z;
    const double apart = std::sqrt(x * x + z * z);
    const double to_go = apart - (goal ? 0 : distance);
    if (to_go > 0) {
        const double share = std::min(sprint, to_go) / apart;
        hunter_x += x * share;
        hunter_z += z * share;
    }
    if (real_ground) {
        keep_on_land(old_x, old_z);
        go_round(std::hypot(hunter_x - old_x, hunter_z - old_z), to_go);
    }
    place_hunter();
}

void game::monster_fight::go_round(const double moved, const double to_go) {
    const bool stuck = to_go > no_step && moved < no_step;
    const double apart = std::hypot(field<float>(position) - hunter_x, field<float>(position + 8) - hunter_z);
    const bool above_or_below = apart < 2 * distance && std::abs(hunter_y - field<float>(ground_height)) > other_floor;
    no_way = stuck || above_or_below ? no_way + 1 : 0;
    const bool digs = field<std::uint8_t>(state) == hidden && (field<std::uint32_t>(ground_flags) & water) == 0;
    if (no_way >= time_to_go_round && !digs) {
        no_way = 0;
        const double old_x = hunter_x;
        const double old_y = hunter_y;
        const double old_z = hunter_z;
        if (!land_hunter()) {
            hunter_x = old_x;
            hunter_y = old_y;
            hunter_z = old_z;
        }
    }
}

void game::monster_fight::keep_on_land(const double old_x, const double old_z) {
    const double new_x = hunter_x;
    const double new_z = hunter_z;
    const double old_y = hunter_y;
    // the whole step, else along one side, else none
    for (const auto& [x, z] : {std::pair{new_x, new_z}, std::pair{new_x, old_z}, std::pair{old_x, new_z}}) {
        machine.write<float>(hunter + position, static_cast<float>(x));
        machine.write<float>(hunter + position + 4, static_cast<float>(old_y));
        machine.write<float>(hunter + position + 8, static_cast<float>(z));
        (void)machine.call(keep_out_of_walls, {hunter, 0}, most_steps_of_frame);
        if (stands_at(machine.read<float>(hunter + position), old_y, machine.read<float>(hunter + position + 8)) && std::abs(hunter_y - old_y) < highest_step) {
            return;
        }
    }
    hunter_x = old_x;
    hunter_y = old_y;
    hunter_z = old_z;
}

void game::monster_fight::place_hunter() {
    for (const auto& [at, height] : {std::pair{position, 0.0}, std::pair{position_before, 0.0}, std::pair{middle, 100.0}}) {
        if (at == position_before && !real_ground) {
            continue;
        }
        machine.write<float>(hunter + at, static_cast<float>(hunter_x));
        machine.write<float>(hunter + at + 4, static_cast<float>(hunter_y + height));
        machine.write<float>(hunter + at + 8, static_cast<float>(hunter_z));
    }
}

void game::monster_fight::run_frame(const bool in_full) {
    set_skeleton(in_full);
    since_gap = in_full ? since_gap + 1 : 0;
    had_gap |= !in_full;
    const int before = get_action();
    run_after_monster();
    (void)machine.call(age_attacks, {attack_manager}, most_steps_of_frame);
    (void)machine.call(move_monster, {monster}, most_steps_of_frame);
    (void)machine.call(move_attacks, {attack_manager}, most_steps_of_frame);
    in_action = get_action() == before ? in_action + 1 : 0;
    if (struck) {
        struck = false;
        machine.write<std::uint8_t>(monster + was_hit, 0);
        for (std::uint32_t part = 0; part <= (whole_damage - part_damage) / 2; part++) {
            machine.write<std::int16_t>(monster + part_damage + 2 * part, 0);
        }
        for (const status one : {status::paralysis, status::stun, status::sleep}) {
            machine.write<std::int16_t>(monster + fields_of(one).dose, 0);
        }
        // it must not die of it
        machine.write<std::int16_t>(monster + health, field<std::int16_t>(full_health));
    }
}

void game::monster_fight::step() {
    run_frame(false);
}

void game::monster_fight::step_in_full() {
    run_frame(true);
}

game::monster_pose game::monster_fight::look_after(const int frames) {
    for (int left = frames; left > 0; left--) {
        run_frame(left <= frames_to_settle + 1);
    }
    return pose();
}

game::monster_pose game::monster_fight::pose() {
    if (!is_settled()) {
        throw std::runtime_error("The pose of the monster is not settled yet");
    }
    monster_pose out{field<std::uint8_t>(action_group), field<std::uint8_t>(action_number), field<std::uint8_t>(state), is_fighting(), false, {}};
    for (const auto& [address, part, _] : spheres) {
        (void)machine.call(place_sphere, {monster, address, sphere_place}, most_steps_of_frame);
        const attack_shape sphere = placed_shape();
        const double one_height = sphere.from.at(1) - hunter_y;
        const double other_height = sphere.to.at(1) - hunter_y;
        const double low = std::min(one_height, other_height);
        const double high = std::max(one_height, other_height);
        std::optional<part_height>& height = out.parts.at(static_cast<std::size_t>(part));
        height = height ? part_height{std::min(height->low, low - sphere.radius), std::max(height->high, high + sphere.radius)} : part_height{low - sphere.radius, high + sphere.radius};

        // the nearest point of the line between the two, seen from above
        const double x = sphere.from.at(0) - hunter_x;
        const double z = sphere.from.at(2) - hunter_z;
        const double along_x = sphere.to.at(0) - sphere.from.at(0);
        const double along_z = sphere.to.at(2) - sphere.from.at(2);
        const double length = along_x * along_x + along_z * along_z;
        const double share = length > 0 ? std::clamp(-(x * along_x + z * along_z) / length, 0.0, 1.0) : 0;
        const double near_x = x + share * along_x;
        const double near_z = z + share * along_z;
        out.near |= std::sqrt(near_x * near_x + near_z * near_z) - sphere.radius <= reach;
    }
    return out;
}

game::body_places game::monster_fight::places() {
    if (!is_settled()) {
        throw std::runtime_error("The parts of the monster are not settled yet");
    }
    std::array<std::vector<part_place>, parts> found;
    for (const auto& [address, part, _] : spheres) {
        (void)machine.call(place_sphere, {monster, address, sphere_place}, most_steps_of_frame);
        const attack_shape sphere = placed_shape();
        found.at(static_cast<std::size_t>(part)).push_back({std::midpoint(sphere.from.at(0), sphere.to.at(0)), std::midpoint(sphere.from.at(2), sphere.to.at(2)), sphere.radius});
    }
    body_places out{field<float>(position), field<float>(position + 8), hunter_x, hunter_z, field<float>(ground_height), {}};
    for (std::size_t part = 0; part < found.size(); part++) {
        const std::vector<part_place>& all = found.at(part);
        if (all.empty()) {
            continue;
        }
        const auto middle = [&](double part_place::* const axis) { return std::ranges::fold_left(all, 0.0, [axis](const double sum, const part_place& one) { return sum + one.*axis; }) / static_cast<double>(all.size()); };
        const double x = middle(&part_place::x);
        const double z = middle(&part_place::z);
        out.parts.at(part) = *std::ranges::min_element(all, {}, [&](const part_place& one) { return std::hypot(one.x - x, one.z - z); });
    }
    return out;
}

void game::monster_fight::send_hunter(const std::optional<part_place>& there) {
    goal = there;
}

game::hunter_spot game::monster_fight::get_hunter() const {
    return {hunter_x, hunter_z, hunter_y};
}

std::vector<game::body_sphere> game::monster_fight::body() {
    if (!is_settled()) {
        throw std::runtime_error("The body of the monster is not settled yet");
    }
    const double angle = 2 * std::numbers::pi * field<std::uint16_t>(heading) / 65536;
    const double sine = std::sin(angle);
    const double cosine = std::cos(angle);
    const auto from_monster = [&](const point& at) {
        const double x = at.at(0) - field<float>(position);
        const double z = at.at(2) - field<float>(position + 8);
        return point{x * cosine - z * sine, at.at(1) - hunter_y, x * sine + z * cosine};
    };
    std::vector<body_sphere> out;
    for (const auto& [address, part, counted] : spheres) {
        (void)machine.call(place_sphere, {monster, address, sphere_place}, most_steps_of_frame);
        const attack_shape sphere = placed_shape();
        out.push_back({part, counted, sphere.radius, from_monster(sphere.from), from_monster(sphere.to)});
    }
    return out;
}

bool game::monster_fight::is_settled() const {
    return since_gap > (had_gap ? frames_to_settle : 0);
}

int game::monster_fight::get_action() const {
    return field<std::uint8_t>(action_group) * 256 + field<std::uint8_t>(action_number);
}

bool game::monster_fight::is_fighting() const {
    return field<std::uint8_t>(mood) == fights;
}

bool game::monster_fight::is_here() const {
    return field<std::uint16_t>(area) == first_area;
}

bool game::monster_fight::minds_the_quest() const {
    return asked_for_hard;
}

void game::monster_fight::break_part(const int part) {
    if (part < 0 || part >= get_part_count()) {
        throw std::runtime_error(std::format("The monster has no part {}", part));
    }
    const auto number = static_cast<std::uint32_t>(part);
    const int left = field<std::int16_t>(part_health + part_health_length * number);
    machine.write<std::uint8_t>(monster + was_hit, 1);
    machine.write<std::uint8_t>(monster + hit_part, static_cast<std::uint8_t>(part));
    machine.write<std::int16_t>(monster + part_damage + 2 * number, static_cast<std::int16_t>(left / field<float>(damage_factor) + 2));
    machine.write<std::int16_t>(monster + whole_damage, 1);
    struck = true;
}

bool game::monster_fight::can_be_broken() const {
    return is_fighting() && field<std::uint8_t>(action_group) < calm_groups && in_action >= settled;
}

bool game::monster_fight::is_on_the_ground() const {
    return field<std::uint8_t>(state) == on_the_ground;
}

bool game::monster_fight::is_reacting() const {
    return field<std::uint8_t>(action_group) == reaction;
}

int game::monster_fight::get_part_count() const {
    return std::min<int>(field<std::uint8_t>(part_count), healths);
}

void game::monster_fight::give_status(const status which) {
    const status_fields at = fields_of(which);
    machine.write<std::uint8_t>(monster + was_hit, 1);
    machine.write<std::int16_t>(monster + at.dose, field<std::int16_t>(at.threshold));
    machine.write<std::int16_t>(monster + whole_damage, 1);
    struck = true;
}

bool game::monster_fight::is_in_status(const status which) const {
    return field<std::uint8_t>(status_running) != 0 && (field<std::uint8_t>(status_pending) != 0 || (field<std::uint8_t>(statuses) & fields_of(which).bit) != 0);
}

bool game::monster_fight::is_raised() const {
    return field<std::uint8_t>(helplessness) >= 3;
}

void game::monster_fight::enrage() {
    if (!is_angry()) {
        machine.write<std::uint32_t>(monster + moods, field<std::uint32_t>(moods) | gets_angry);
    }
}

bool game::monster_fight::is_angry() const {
    return (field<std::uint32_t>(moods) & angry) != 0;
}

bool game::monster_fight::has_attacks() const {
    return !attacks_in(waits).empty() || !attacks_in(can_hit).empty();
}

std::vector<game::monster_attack> game::monster_fight::attacks() {
    std::vector<monster_attack> out;
    for (const std::uint32_t address : attacks_in(can_hit)) {
        out.push_back(attack_at(address));
    }
    return out;
}

std::vector<std::uint32_t> game::monster_fight::attacks_in(const int state) const {
    constexpr int most_attacks = 1000; // a fight has a few at a time
    int seen = 0;
    std::vector<std::uint32_t> out;
    for (std::uint32_t at = machine.read<std::uint32_t>(attack_manager + first_attack); at != 0; at = machine.read<std::uint32_t>(at + next_attack)) {
        if (machine.read<std::uint8_t>(at + attack_state) == state) {
            out.push_back(at);
        }
        if (++seen > most_attacks) {
            throw std::runtime_error("The list of the attacks of the monster has no end");
        }
    }
    return out;
}

game::monster_attack game::monster_fight::attack_at(const std::uint32_t address) {
    if (!is_settled()) {
        throw std::runtime_error("The attack of the monster is not settled yet");
    }
    monster_attack out{
        .number = machine.read<std::int16_t>(address + attack_number),
        .kind = machine.read<std::uint8_t>(address + attack_kind),
        .might = machine.read<std::uint8_t>(address + attack_might),
        .push = machine.read<std::uint8_t>(address + attack_push),
        .needs_guard_inc = (machine.read<std::uint8_t>(address + attack_flags) & only_guard_inc) != 0,
        .shapes = {}
    };
    // the game goes through the shapes with a pointer, some of them move it on
    const std::uint32_t here = sphere_place + 0x100;
    machine.write<std::uint32_t>(here, machine.read<std::uint32_t>(address + attack_shapes));
    for (int count = 0; count < most_shapes; count++) {
        const auto shape = machine.read<std::uint32_t>(here);
        const int bone = shape == 0 ? no_more_shapes : machine.read<std::int16_t>(shape);
        if (bone == no_more_shapes) {
            return out;
        }
        if (bone == shapes_skip) {
            (void)machine.call(skip_shapes, {address, here}, most_steps_of_frame);
            continue;
        }
        if (bone == shape_on_way) {
            (void)machine.call(place_on_way, {address + attack_place, address + attack_place_before, shape, sphere_place}, most_steps_of_frame);
        }
        else if (bone == shape_beside) {
            (void)machine.call(place_beside, {address + attack_place, shape, sphere_place}, most_steps_of_frame);
        }
        else {
            (void)machine.call(place_sphere, {monster, shape, sphere_place}, most_steps_of_frame);
        }
        out.shapes.push_back(placed_shape());
        machine.write<std::uint32_t>(here, shape + shape_length);
    }
    throw std::runtime_error("An attack of the monster has no end");
}

game::attack_shape game::monster_fight::placed_shape() const {
    const bool stretched = machine.read<std::uint32_t>(sphere_place) == 0;
    const auto point_at = [this](const std::uint32_t at) { return point{machine.read<float>(at), machine.read<float>(at + 4), machine.read<float>(at + 8)}; };
    // a ball has its radius where the other point would be
    return {point_at(sphere_place + 0x10), point_at(sphere_place + (stretched ? 0x20 : 0x10)), machine.read<float>(sphere_place + (stretched ? 0x30 : 0x20))};
}
