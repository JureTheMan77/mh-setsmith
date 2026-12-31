//
// A small table for a tooltip: what it is about in the head, then parts with icons, words and values
//

#ifndef SETSMITH_SHOWN_SHEET_H
#define SETSMITH_SHOWN_SHEET_H

#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include <QMetaType>
#include <QString>

#include "search_session/weapon_attribute.h"

class QWidget;

// the item or the element whose icon it is
using sheet_icon = std::variant<int, user_data::weapon_attribute>;

enum class sheet_tone { plain, good, bad };

class sheet_line {
private:
    std::optional<sheet_icon> icon;
    QString words;
    QString value;
    sheet_tone tone;

public:
    explicit sheet_line(std::optional<sheet_icon> icon, QString words, QString value = {}, const sheet_tone tone = sheet_tone::plain)
        : icon(std::move(icon)), words(std::move(words)), value(std::move(value)), tone(tone) {
    }

    [[nodiscard]] const std::optional<sheet_icon>& get_icon() const {
        return icon;
    }

    [[nodiscard]] const QString& get_words() const {
        return words;
    }

    // on the right, may be empty
    [[nodiscard]] const QString& get_value() const {
        return value;
    }

    // of the words
    [[nodiscard]] sheet_tone get_tone() const {
        return tone;
    }

    [[nodiscard]] bool operator==(const sheet_line&) const = default;
};

class sheet_part {
private:
    QString heading;
    std::vector<sheet_line> lines;

public:
    sheet_part(QString heading, std::vector<sheet_line> lines) : heading(std::move(heading)), lines(std::move(lines)) {
    }

    // may be empty
    [[nodiscard]] const QString& get_heading() const {
        return heading;
    }

    [[nodiscard]] const std::vector<sheet_line>& get_lines() const {
        return lines;
    }

    [[nodiscard]] bool operator==(const sheet_part&) const = default;
};

class shown_sheet {
private:
    std::vector<sheet_line> heads;
    std::vector<sheet_part> parts;
    QString told;

public:
    shown_sheet() = default; // for QVariant

    shown_sheet(std::vector<sheet_line> heads, std::vector<sheet_part> parts, QString told = {}) : heads(std::move(heads)), parts(std::move(parts)), told(std::move(told)) {
    }

    // what it is about, with a plus between two
    [[nodiscard]] const std::vector<sheet_line>& get_heads() const {
        return heads;
    }

    [[nodiscard]] const std::vector<sheet_part>& get_parts() const {
        return parts;
    }

    // a description by the game, may be empty
    [[nodiscard]] const QString& get_told() const {
        return told;
    }

    [[nodiscard]] bool operator==(const shown_sheet&) const = default;
};
Q_DECLARE_METATYPE(shown_sheet)

// the widget and its children show this
void show_sheet(QWidget* widget, const shown_sheet& sheet);
[[nodiscard]] std::optional<shown_sheet> sheet_shown_by(const QWidget* widget);

#endif //SETSMITH_SHOWN_SHEET_H
