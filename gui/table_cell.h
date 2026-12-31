//
// One cell of a table in the reference
//

#ifndef SETSMITH_TABLE_CELL_H
#define SETSMITH_TABLE_CELL_H

#include <optional>
#include <utility>

#include <QString>

#include "reference/reference_subject.h"

class table_cell {
public:
    enum class look { plain, quiet, number, link };

private:
    QString text;
    look shown;
    std::optional<user_data::reference_subject> subject;

    table_cell(QString text, const look shown, const std::optional<user_data::reference_subject>& subject = std::nullopt)
        : text(std::move(text)), shown(shown), subject(subject) {
    }

public:
    [[nodiscard]] static table_cell plain(QString text) {
        return {std::move(text), look::plain};
    }

    [[nodiscard]] static table_cell quiet(QString text) {
        return {std::move(text), look::quiet};
    }

    // on the right of its column
    [[nodiscard]] static table_cell number(QString text) {
        return {std::move(text), look::number};
    }

    // icon and name, a click opens it
    [[nodiscard]] static table_cell link(QString name, const user_data::reference_subject& subject) {
        return {std::move(name), look::link, subject};
    }

    [[nodiscard]] const QString& get_text() const {
        return text;
    }

    [[nodiscard]] look get_look() const {
        return shown;
    }

    // only of a link
    [[nodiscard]] const std::optional<user_data::reference_subject>& get_subject() const {
        return subject;
    }
};

#endif //SETSMITH_TABLE_CELL_H
