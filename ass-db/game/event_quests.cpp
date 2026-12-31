#include "event_quests.h"

#include <cstdint>
#include <format>
#include <stdexcept>
#include <string>

#include "../util/bytes.h"

namespace {
    // the table starts with its name, every block after it is the open file of one quest
    constexpr std::size_t heading = 48;
    constexpr std::size_t block = 8880;
    constexpr std::size_t header_pointer = 0x0;
    constexpr std::size_t id_at = 0x18;

    struct event_table {
        std::size_t subfile;
        std::string name;
        std::size_t count;
    };

    std::vector<std::string> blocks_of(const std::string& file, const event_table& table) {
        const std::size_t start = file.find(table.name);
        if (start == std::string::npos || !bytes::fits(file, start + heading, table.count * block)) {
            throw std::runtime_error(std::format("Subfile {} of DATA.BIN does not hold the {} quests of {}", table.subfile, table.count, table.name));
        }
        if (const std::size_t end = start + heading + table.count * block; bytes::fits(file, end, sizeof(std::uint32_t)) && bytes::u32(file, end + header_pointer) != 0) {
            throw std::runtime_error(std::format("Subfile {} of DATA.BIN holds more than {} quests of {}", table.subfile, table.count, table.name));
        }
        std::vector<std::string> out;
        for (std::size_t number = 0; number < table.count; number++) {
            out.push_back(file.substr(start + heading + number * block, block));
        }
        return out;
    }
}

std::vector<game::quest> game::read_event_quests(const loaded_module& eboot, const subfile_reader& subfile, const quest_words& words) {
    std::vector<quest> out;
    for (const event_table& table : {event_table{event_subfile, "EventQstTbl", 38}, event_table{challenge_subfile, "ArenaQstTbl", 14}}) {
        for (const std::string& open : blocks_of(subfile(table.subfile), table)) {
            out.push_back(read_quest_sheet(eboot, open, bytes::u16(open, bytes::u32(open, header_pointer) + id_at), words));
        }
    }
    return out;
}
