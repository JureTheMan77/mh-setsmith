#include "felyne_looks.h"

#include <map>

std::string felyne_looks::item_of(const user_data::food_kind kind) {
    using user_data::food_kind;
    switch (kind) {
        case food_kind::meat: return "Raw Meat";
        case food_kind::vegetable: return "Herb";
        case food_kind::fish: return "Rare Fish";
        case food_kind::bran: return "Giant Corn";
        case food_kind::fruit: return "Tropical Berry";
        case food_kind::milk: return "Cool Drink";
        case food_kind::drink: return "Small Barrel";
    }
    return {};
}

std::string felyne_looks::item_of(const user_data::meal_effect effect) {
    using user_data::meal_effect;
    switch (effect) {
        case meal_effect::attack: return "Powertalon";
        case meal_effect::defence: return "Armor Sphere";
        case meal_effect::health: return "Potion";
        case meal_effect::stamina: return "Power Juice";
        case meal_effect::fire:
        case meal_effect::water:
        case meal_effect::thunder:
        case meal_effect::ice:
        case meal_effect::dragon: return {};
    }
    return {};
}

std::string felyne_looks::item_of(const std::string& skill) {
    // without the [Hi] and [Lo] of the game
    static const std::map<std::string, std::string> items{
        {"FelyneDismantle", "Throwing Knife"},
        {"Felyne Negotiations", "VeggieElderTcket"},
        {"Felyne Culinary Arts", "Well-Done Steak"},
        {"Felyne Medicine", "Potion"},
        {"FelyneMartialArts", "Power Juice"},
        {"Felyne Gunpowder", "Lg Barrel-Bomb"},
        {"FelyneSpecialAttack", "Poison Smoke Bmb"},
        {"Felyne Defense", "Armor Sphere"},
        {"Felyne Woodwinds", "Flute"},
        {"Felyne Frugality", "Iron Pickaxe"},
        {"Felyne Charisma", "Lynian Info"},
        {"Felyne Combine", "Book of Combos 1"},
        {"Felyne Gathering", "Herb"},
        {"Felyne Aim", "Normal S Lv1"},
        {"Mega Lucky Cat", "Tigrex Coin"},
        {"Ultra Lucky Cat", "Khezu Coin"},
        {"Crazy Lucky Cat", "Kut-Ku Coin"},
        {"Felyne Heroics", "Demondrug"},
        {"Felyne Blunt Force", "Whetstone"},
        {"Felyne Great Break", "Powertalon"},
        {"Felyne Escape", "Mega Juice"},
        {"Felyne Throw", "Stone"},
        {"Felyne Courage", "Sonic Bomb"},
        {"Felyne Supercat", "Wyvern Egg"},
        {"Felyne Strongcat", "Herbivore Egg"},
        {"Felyne Fear Factor", "Giadrome Skull"},
        {"Felyne Ballooner", "Binoculars"},
        {"Felyne Explorer", "Map"},
        {"Felyne Exchanger", "Pokke Ticket"},
        {"Felyne Gastronomy", "Gourmet Fish"},
        {"FelyneResilience", "Mega Potion"},
        {"Felyne Temper", "Crag S Lv1"},
        {"Felyne Kickboxer", "Powercharm"},
        {"Felyne Fighter", "Power Pill"},
        {"Felyne Vine Climber", "Ivy"},
        {"Felyne Vine Master", "Ivy"},
        {"Felyne Supercarver", "Throwing Knife"},
        {"Felyne Landing", "Vespoid Wing"},
        {"Felyne Constructor", "Iron Ore"},
        {"Felyne Dance", "Demon Flute"},
        {"Felyne Bulldozer", "Pellet S Lv1"},
        {"Felyne Scavenger", "Wyvern Tears"},
        {"Felyne Bonus Skills", "Ancient Potion"},
        {"Felyne Knock-Out", "Flash Bomb"},
    };
    const auto found = items.find(skill.substr(0, skill.find('[')));
    return found != items.end() ? found->second : std::string();
}
