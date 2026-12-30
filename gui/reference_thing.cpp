#include "reference_thing.h"

#include <stdexcept>

shown_thing thing_of(const user_data::reference_subject& subject) {
    using user_data::gear_kind;
    using user_data::gear_ref;
    using user_data::reference_kind;
    switch (subject.get_kind()) {
        case reference_kind::material: return subject.get_id();
        case reference_kind::decoration: return gear_ref(gear_kind::decoration, subject.get_id());
        case reference_kind::armor: return gear_ref(gear_kind::piece, subject.get_id());
        case reference_kind::weapon: return gear_ref(gear_kind::weapon, subject.get_id());
    }
    throw std::invalid_argument("a subject of no kind");
}
