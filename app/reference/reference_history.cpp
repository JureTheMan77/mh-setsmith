#include "reference_history.h"

void user_data::reference_history::visit(const reference_subject& subject, const std::optional<reference_subject>& sought) {
    if (!places.empty()) {
        if (places[current].get_subject() == subject && places[current].get_sought() == sought) {
            return;
        }
        current++;
        places.erase(places.begin() + static_cast<std::ptrdiff_t>(current), places.end());
    }
    places.emplace_back(subject, 0, sought);
}

void user_data::reference_history::keep_scroll(const int scroll) {
    if (!places.empty()) {
        places[current] = reference_place(places[current].get_subject(), scroll, places[current].get_sought());
    }
}

bool user_data::reference_history::can_go_back() const {
    return current > 0;
}

bool user_data::reference_history::can_go_forward() const {
    return current + 1 < places.size();
}

std::optional<user_data::reference_place> user_data::reference_history::back() {
    if (!can_go_back()) {
        return std::nullopt;
    }
    current--;
    return places[current];
}

std::optional<user_data::reference_place> user_data::reference_history::forward() {
    if (!can_go_forward()) {
        return std::nullopt;
    }
    current++;
    return places[current];
}

void user_data::reference_history::clear() {
    places.clear();
    current = 0;
}
