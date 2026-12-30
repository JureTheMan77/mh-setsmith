#include "part_words.h"

QString part_word(const user_data::body_part part) {
    using enum user_data::body_part;
    switch (part) {
    case head: return qtTrId("part.head");
    case neck: return qtTrId("part.neck");
    case back: return qtTrId("part.back");
    case belly: return qtTrId("part.belly");
    case tail: return qtTrId("part.tail");
    case wings: return qtTrId("part.wings");
    case legs: return qtTrId("part.legs");
    case back_and_tail_fin: return qtTrId("part.back-and-tail-fin");
    case fins: return qtTrId("part.fins");
    case body: return qtTrId("part.body");
    case back_and_tail: return qtTrId("part.back-and-tail");
    case feet: return qtTrId("part.feet");
    case shell: return qtTrId("part.shell");
    case claws: return qtTrId("part.claws");
    case arms: return qtTrId("part.arms");
    case front_legs: return qtTrId("part.front-legs");
    case hind_legs: return qtTrId("part.hind-legs");
    case horn: return qtTrId("part.horn");
    case front_tentacles: return qtTrId("part.front-tentacles");
    case side_tentacles: return qtTrId("part.side-tentacles");
    case blades: return qtTrId("part.blades");
    }
    return {};
}
