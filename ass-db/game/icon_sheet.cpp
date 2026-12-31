#include "icon_sheet.h"

#include <array>
#include <cstdint>
#include <format>
#include <stdexcept>

#include "../util/bytes.h"

namespace {
    // the EBOOT has one segment, address 0x08804000 at file offset 0x25B4
    constexpr std::uint32_t eboot_base = 0x08801A4C;
    // sprite records of 12 bytes: x, y, width, height, flag, page (u16 each)
    constexpr std::uint32_t sprite_table = 0x089366F0;
    constexpr size_t sprite_record = 12;
    constexpr int icon_page = 11;
    constexpr int status_page = 0;
    // u16 sprite per status of a hunter, FUN_08841ad0 draws them beside the names of the players: poison, sleep, paralysis, then others
    constexpr std::uint32_t status_sprites = 0x08938134;
    constexpr int mark_width = 12;
    constexpr int mark_height = 16;
    // immediate in FUN_08822a84, the details screen of a hunting horn
    constexpr int note_sprite = 0x177;
    // u16 sprite per item icon, the small ones 0x70 bytes later
    constexpr std::uint32_t item_icon_sprites = 0x08938014;
    constexpr std::uint32_t small_item_icons = 0x70;
    // u16 sprite per weapon class, the small ones 22 bytes later
    constexpr std::uint32_t weapon_sprites = 0x089383C8;
    constexpr std::uint32_t small_weapons = 22;
    // byte sprite per armor kind (0 legs, 1 helm, 2 chest, 3 arms, 4 waist), the small ones 5 bytes later
    constexpr std::uint32_t armor_sprites = 0x089383F4;
    constexpr std::uint32_t small_armor = 5;
    // immediates in the code at 0x0883050C and 0x08830508
    constexpr int empty_weapon_sprite = 0x71;
    constexpr int small_empty_weapon_sprite = 0xE1;
    // item records of 0x18 bytes, icon at +5, colour at +6
    constexpr std::uint32_t item_records = 0x0899A238;
    constexpr std::uint32_t item_record = 0x18;
    // u32 price, FUN_09aa4058 charges half of it for a decoration
    constexpr size_t item_price = 0x0C;
    constexpr std::uint32_t zenny_cap = 9999999;
    // r, g, b and a spare byte per item colour
    constexpr std::uint32_t item_colours = 0x08937FA4;
    constexpr int decoration_icon = 43;
    constexpr int colour_count = 11;
    constexpr int black_colour = 9;
    constexpr int weapon_classes = 11;

    size_t offset_of(const std::uint32_t address) {
        return address - eboot_base;
    }

    struct sprite {
        int x;
        int y;
        int width;
        int height;
        int image;
    };

    sprite sprite_of(const std::string& eboot, const int id, const int wanted_page = icon_page) {
        const size_t at = offset_of(sprite_table) + static_cast<size_t>(id) * sprite_record;
        const int page = bytes::u16(eboot, at + 10);
        if (page != wanted_page) {
            throw std::runtime_error(std::format("Sprite {} is on page {}, not on page {}", id, page, wanted_page));
        }
        return {bytes::u16(eboot, at), bytes::u16(eboot, at + 2), bytes::u16(eboot, at + 4), bytes::u16(eboot, at + 6), bytes::u16(eboot, at + 8) & 1};
    }

    game::rgba_image cut(const std::vector<game::rgba_image>& sheet, const sprite& part, const int id) {
        if (static_cast<size_t>(part.image) >= sheet.size()) {
            throw std::runtime_error(std::format("Sprite {} needs image {} of the icon texture", id, part.image));
        }
        const game::rgba_image& from = sheet.at(static_cast<size_t>(part.image));
        if (part.width <= 0 || part.height <= 0 || part.x + part.width > from.width || part.y + part.height > from.height) {
            throw std::runtime_error(std::format("Sprite {} lies outside its image", id));
        }
        game::rgba_image out{part.width, part.height, {}};
        for (int row = 0; row < part.height; row++) {
            const size_t start = 4 * (static_cast<size_t>(part.y + row) * static_cast<size_t>(from.width) + static_cast<size_t>(part.x));
            out.pixels += from.pixels.substr(start, 4 * static_cast<size_t>(part.width));
        }
        return out;
    }

    // the PSP keeps a texture in blocks of 16 bytes by 8 rows, block after block along each band of rows
    std::string unswizzle(const std::string& data, const size_t row_bytes, const size_t rows) {
        if (row_bytes % 16 != 0 || rows % 8 != 0) {
            throw std::runtime_error(std::format("A texture of {} bytes by {} rows is not made of whole blocks", row_bytes, rows));
        }
        std::string out(data.size(), '\0');
        size_t from = 0;
        for (size_t band = 0; band < rows / 8; band++) {
            for (size_t block = 0; block < row_bytes / 16; block++) {
                for (size_t row = 0; row < 8; row++) {
                    out.replace((band * 8 + row) * row_bytes + block * 16, 16, data, from, 16);
                    from += 16;
                }
            }
        }
        return out;
    }

    void check_sizes(const std::vector<game::icon>& icons) {
        for (const game::icon& one : icons) {
            if (one.image.width != one.size || one.image.height != one.size) {
                throw std::runtime_error(std::format("The {} icon of size {} is {} by {}", one.name, one.size, one.image.width, one.image.height));
            }
        }
    }

    // a mark of the quest screen, white or in its own colours
    game::icon mark_of(const std::string& eboot, const std::vector<game::rgba_image>& sheet, const std::string& name, const int id) {
        game::icon out{name, mark_height, cut(sheet, sprite_of(eboot, id, status_page), id)};
        if (out.image.width != mark_width || out.image.height != mark_height) {
            throw std::runtime_error(std::format("The {} icon is {} by {}", name, out.image.width, out.image.height));
        }
        return out;
    }

    void need(const std::string& file, const size_t end) {
        if (end > file.size()) {
            throw std::runtime_error("The TMH0.14 file ends before its images do");
        }
    }
}

std::vector<game::rgba_image> game::tmh_images(const std::string& file) {
    need(file, 16);
    if (file.substr(0, 8) != ".TMH0.14") {
        throw std::runtime_error("The icon texture is not a TMH0.14 file");
    }
    const std::uint32_t count = bytes::u32(file, 8);
    std::vector<rgba_image> images;
    size_t at = 16;
    for (std::uint32_t number = 0; number < count; number++) {
        need(file, at + 32);
        const std::uint32_t length = bytes::u32(file, at);
        const std::uint32_t pixel_block = bytes::u32(file, at + 16);
        const std::uint32_t format = bytes::u32(file, at + 24);
        const int width = bytes::u16(file, at + 28);
        const int height = bytes::u16(file, at + 30);
        if (format != 4 && format != 5) {
            throw std::runtime_error(std::format("Image {} of the icon texture has pixel format {}", number, format));
        }
        const size_t row_bytes = format == 5 ? static_cast<size_t>(width) : static_cast<size_t>(width) / 2;
        if (pixel_block < 16 || pixel_block - 16 != row_bytes * static_cast<size_t>(height)) {
            throw std::runtime_error(std::format("Image {} of the icon texture has a pixel block of the wrong length", number));
        }
        const size_t palette = at + 16 + pixel_block;
        need(file, palette + 16);
        const std::uint32_t palette_format = bytes::u32(file, palette + 8);
        const size_t colours = bytes::u16(file, palette + 12);
        if (palette_format != 3 || colours != (format == 5 ? 256u : 16u)) {
            throw std::runtime_error(std::format("Image {} of the icon texture has an unknown palette", number));
        }
        need(file, palette + 16 + 4 * colours);
        if (length < 16 + pixel_block + 16 + 4 * colours) {
            throw std::runtime_error(std::format("Image {} of the icon texture is longer than its header says", number));
        }
        const std::string indices = unswizzle(file.substr(at + 32, pixel_block - 16), row_bytes, static_cast<size_t>(height));
        rgba_image image{width, height, {}};
        image.pixels.reserve(4 * static_cast<size_t>(width) * static_cast<size_t>(height));
        for (size_t pixel = 0; pixel < static_cast<size_t>(width) * static_cast<size_t>(height); pixel++) {
            size_t index;
            if (format == 5) {
                index = static_cast<unsigned char>(indices.at(pixel));
            }
            else {
                const auto both = static_cast<unsigned char>(indices.at(pixel / 2));
                // the low half of a byte is the left pixel
                index = pixel % 2 == 0 ? both & 0x0F : both >> 4;
            }
            image.pixels += file.substr(palette + 16 + 4 * index, 4);
        }
        images.push_back(std::move(image));
        at += length;
    }
    return images;
}

game::rgba_image game::read_sprite(const std::string& eboot, const std::vector<rgba_image>& sheet, const int id, const int page) {
    return cut(sheet, sprite_of(eboot, id, page), id);
}

std::vector<game::icon> game::read_icons(const std::string& eboot, const std::vector<rgba_image>& sheet) {
    std::vector<icon> out;
    const auto add = [&](const std::string& name, const int large, const int small) {
        out.push_back({name, 24, cut(sheet, sprite_of(eboot, large), large)});
        out.push_back({name, 16, cut(sheet, sprite_of(eboot, small), small)});
    };
    // the window's order of the five types, armor kinds of the game
    const std::array<std::pair<const char*, std::uint32_t>, 5> armor = {{{"helmet", 1}, {"plate", 2}, {"gauntlets", 3}, {"waist", 4}, {"leggings", 0}}};
    for (const auto& [name, kind] : armor) {
        add(name, bytes::u8(eboot, offset_of(armor_sprites + kind)), bytes::u8(eboot, offset_of(armor_sprites + small_armor + kind)));
    }
    add("no_weapon", empty_weapon_sprite, small_empty_weapon_sprite);
    for (std::uint32_t kind = 0; kind < weapon_classes; kind++) {
        add(std::format("weapon_{}", kind), bytes::u16(eboot, offset_of(weapon_sprites + 2 * kind)),
            bytes::u16(eboot, offset_of(weapon_sprites + small_weapons + 2 * kind)));
    }
    add("decoration", bytes::u16(eboot, offset_of(item_icon_sprites + 2 * decoration_icon)),
        bytes::u16(eboot, offset_of(item_icon_sprites + small_item_icons + 2 * decoration_icon)));
    check_sizes(out);
    return out;
}

std::vector<game::icon> game::read_item_icons(const std::string& eboot, const std::vector<rgba_image>& sheet, const std::set<int>& icons) {
    std::vector<icon> out;
    for (const int number : icons) {
        const int large = bytes::u16(eboot, offset_of(item_icon_sprites + 2 * static_cast<std::uint32_t>(number)));
        const int small = bytes::u16(eboot, offset_of(item_icon_sprites + small_item_icons + 2 * static_cast<std::uint32_t>(number)));
        out.push_back({std::format("item_{}", number), 24, cut(sheet, sprite_of(eboot, large), large)});
        out.push_back({std::format("item_{}", number), 16, cut(sheet, sprite_of(eboot, small), small)});
    }
    check_sizes(out);
    return out;
}

std::vector<game::icon> game::read_status_icons(const std::string& eboot, const std::vector<rgba_image>& sheet) {
    std::vector<icon> out;
    std::uint32_t at = status_sprites;
    for (const char* name : {"poison", "sleep", "paralysis"}) {
        out.push_back(mark_of(eboot, sheet, name, bytes::u16(eboot, offset_of(at))));
        at += 2;
    }
    return out;
}

std::vector<game::icon> game::read_monster_icons(const std::vector<rgba_image>& sheet, const std::set<int>& cells) {
    constexpr int image = 2;
    std::vector<icon> out;
    for (const int cell : cells) {
        const sprite part = {cell % monster_icons_in_row * monster_icon_size, cell / monster_icons_in_row * monster_icon_size, monster_icon_size, monster_icon_size, image};
        out.push_back({std::format("monster_{}", cell), monster_icon_size, cut(sheet, part, cell)});
    }
    return out;
}

game::icon game::read_note_icon(const std::string& eboot, const std::vector<rgba_image>& sheet) {
    return mark_of(eboot, sheet, "note", note_sprite);
}

game::item_look game::item_look_of(const std::string& eboot, const int item) {
    const size_t record = offset_of(item_records) + static_cast<size_t>(item) * item_record;
    const int icon = bytes::u8(eboot, record + 5);
    const int colour = bytes::u8(eboot, record + 6);
    if (colour >= colour_count) {
        throw std::runtime_error(std::format("Item {} has icon colour {}", item, colour));
    }
    const size_t at = offset_of(item_colours) + 4 * static_cast<size_t>(colour);
    return {icon, bytes::u8(eboot, at) << 16 | bytes::u8(eboot, at + 1) << 8 | bytes::u8(eboot, at + 2)};
}

std::uint32_t game::decoration_price(const std::string& eboot, const int item) {
    const std::uint32_t price = bytes::u32(eboot, offset_of(item_records) + static_cast<size_t>(item) * item_record + item_price);
    if (price > zenny_cap) {
        throw std::runtime_error(std::format("Decoration item {} has price {}", item, price));
    }
    return price;
}

int game::decoration_colour(const std::string& eboot, const int item) {
    const item_look look = item_look_of(eboot, item);
    if (look.icon != decoration_icon) {
        throw std::runtime_error(std::format("Item {} has icon {}, not the decoration icon", item, look.icon));
    }
    if (bytes::u8(eboot, offset_of(item_records) + static_cast<size_t>(item) * item_record + 6) == black_colour) {
        throw std::runtime_error(std::format("Item {} has the black icon colour", item));
    }
    return look.colour;
}
