#include "attribute_name.h"

#include <map>
#include <stdexcept>

namespace user_data {
    weapon_attribute attribute_named(const std::string& name) {
        using enum weapon_attribute;
        static const std::map<std::string, weapon_attribute> kinds = {{"fire", fire}, {"water", water}, {"thunder", thunder}, {"dragon", dragon},
                                                                      {"ice", ice}, {"poison", poison}, {"paralysis", paralysis}, {"sleep", sleep}};
        const auto found = kinds.find(name);
        if (found == kinds.end()) {
            throw std::runtime_error("The game data holds the unknown weapon attribute " + name);
        }
        return found->second;
    }
} // user_data
