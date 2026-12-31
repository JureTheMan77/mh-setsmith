//
// The icons of pieces, weapons and decorations, read from the game's texture and the sprite tables of the EBOOT.
// The pixels never go into the repository.
//

#ifndef MHFU_ASS_DB_ICON_SHEET_H
#define MHFU_ASS_DB_ICON_SHEET_H

#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace game {
    // RGBA8888, row after row
    struct rgba_image {
        int width;
        int height;
        std::string pixels;
    };

    // name helmet to leggings, no_weapon, weapon_0 to weapon_10 by weapon class, decoration, poison, sleep, paralysis, note; size 24 or 16, monsters 36
    struct icon {
        std::string name;
        int size;
        rgba_image image;
    };

    // the subfile of DATA.BIN with the icon texture, as iso::data_bin::subfile counts
    constexpr size_t icon_subfile = 5322;

    // the one with the marks of the quest screen
    constexpr size_t status_subfile = 17;

    // every image of a TMH0.14 file, runtime_error on anything else
    std::vector<rgba_image> tmh_images(const std::string& file);

    // one part of the images by the sprite tables of the EBOOT, runtime_error when it belongs to another page of them
    rgba_image read_sprite(const std::string& eboot, const std::vector<rgba_image>& sheet, int id, int page);

    // the 36 icons cut from the images of the icon subfile by the sprite tables of the EBOOT
    std::vector<icon> read_icons(const std::string& eboot, const std::vector<rgba_image>& sheet);

    // the icon number and its colour 0xRRGGBB of an item
    struct item_look {
        int icon;
        int colour;
    };

    // from the item record of the EBOOT, runtime_error on a colour the game does not have
    item_look item_look_of(const std::string& eboot, int item);

    // icons item_<n> of sizes 24 and 16 for the given item icon numbers
    std::vector<icon> read_item_icons(const std::string& eboot, const std::vector<rgba_image>& sheet, const std::set<int>& icons);

    // poison, sleep and paralysis in the colours of the game, 12 by 16, cut from the images of the status subfile
    std::vector<icon> read_status_icons(const std::string& eboot, const std::vector<rgba_image>& sheet);

    constexpr int monster_icon_size = 36;
    constexpr int monster_icons_in_row = 7;

    // icons monster_<n> in the colours of the game for the given cells of the third image, counted row after row
    std::vector<icon> read_monster_icons(const std::vector<rgba_image>& sheet, const std::set<int>& cells);

    // the note of a hunting horn, white, 12 by 16, from the same images
    icon read_note_icon(const std::string& eboot, const std::vector<rgba_image>& sheet);

    // the colour 0xRRGGBB the game gives the icon of a decoration item, runtime_error when it is no decoration icon
    int decoration_colour(const std::string& eboot, int item);

    // the price of the item record (+0x0C), runtime_error on 0 or more than the zenny cap 9999999
    std::uint32_t decoration_price(const std::string& eboot, int item);
}

#endif //MHFU_ASS_DB_ICON_SHEET_H
