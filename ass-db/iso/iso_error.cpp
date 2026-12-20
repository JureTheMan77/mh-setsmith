#include "iso_error.h"

iso::iso_error::iso_error(const reason why, const std::string& what) : std::runtime_error(what), why(why) {
}

iso::iso_error::reason iso::iso_error::get_reason() const {
    return why;
}
