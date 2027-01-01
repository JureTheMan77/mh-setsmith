//
// One cell of a table in the reference
//

#ifndef SETSMITH_TABLE_CELL_H
#define SETSMITH_TABLE_CELL_H

#include <memory>
#include <optional>
#include <utility>

#include <QIcon>
#include <QString>

#include "reference/reference_subject.h"

class route_graph;

class table_cell {
public:
    enum class look { plain, quiet, number, link, head, icon, graph };

private:
    QString text;
    look shown;
    std::optional<user_data::reference_subject> subject;
    QIcon mark;
    QString tip;
    std::shared_ptr<const route_graph> graph;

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

    // above a column of numbers
    [[nodiscard]] static table_cell head(QString text) {
        return {std::move(text), look::head};
    }

    // an icon above a column of numbers, its name is the tooltip
    [[nodiscard]] static table_cell icon(const QIcon& icon, QString name) {
        return table_cell(std::move(name), look::icon).with_mark(icon);
    }

    // the ways of a monster instead of the text
    [[nodiscard]] static table_cell ways(QString text, std::shared_ptr<const route_graph> graph) {
        table_cell out(std::move(text), look::graph);
        out.graph = std::move(graph);
        return out;
    }

    // the same with an icon in front of the text
    [[nodiscard]] table_cell with_mark(const QIcon& icon) const {
        table_cell out = *this;
        out.mark = icon;
        return out;
    }

    // the same with a tooltip
    [[nodiscard]] table_cell with_tip(QString words) const {
        table_cell out = *this;
        out.tip = std::move(words);
        return out;
    }

    // empty for a cell without one
    [[nodiscard]] const QString& get_tip() const {
        return tip;
    }

    [[nodiscard]] const QString& get_text() const {
        return text;
    }

    // null for a cell without one, a link has the icon of what it opens
    [[nodiscard]] const QIcon& get_mark() const {
        return mark;
    }

    // only of ways
    [[nodiscard]] const route_graph* get_graph() const {
        return graph.get();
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
