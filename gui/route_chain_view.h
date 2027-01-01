//
// The way of a monster without the map: its stops in rounds, an arrow for everywhere it may go from each
//

#ifndef SETSMITH_ROUTE_CHAIN_VIEW_H
#define SETSMITH_ROUTE_CHAIN_VIEW_H

#include <cstddef>
#include <vector>

#include <QColor>
#include <QPointF>
#include <QString>

#include "reference/creature_route.h"
#include "reference/zone_page.h"
#include "route_arrow.h"
#include "zoomed_widget.h"

class route_chain_view : public zoomed_widget {
    Q_OBJECT

private:
    struct stop {
        QString name;
        QPointF place; // an arrow is 1 long
        bool is_nest;
        QString choices; // nothing for a stop with one way out
    };

    struct turn {
        std::size_t from;
        std::size_t to;
        double chance;
        bool has_back; // another one goes the other way
    };

    QColor colour;
    std::vector<stop> stops;
    std::vector<turn> turns;
    int widest = 0; // room on the page, 0 for as much as it wants
    std::size_t step = 0; // of the zoom
    QSizeF laid; // without the zoom
    double first_scale = 1; // it fills its frame with it

    [[nodiscard]] QSizeF stop_size(const QString& name) const;
    // it stands where it has no room to lie
    [[nodiscard]] bool is_standing() const;
    [[nodiscard]] QPointF place_of(const stop& one) const;
    // of an arrow, smaller where there is no room
    [[nodiscard]] double unit() const;
    [[nodiscard]] route_arrow arrow_of(const turn& one, const std::vector<QRectF>& places) const;
    // without the zoom
    [[nodiscard]] std::vector<QRectF> laid_stops() const;
    [[nodiscard]] std::vector<arrow_label> laid_labels() const;
    [[nodiscard]] QSizeF laid_size() const;
    // after every change of the room or the font, the zoom leaves the frame as it is
    void take_frame();
    [[nodiscard]] double scale() const;
    [[nodiscard]] QRectF in_view(const QRectF& place) const;

protected:
    void paintEvent(QPaintEvent* event) override;
    bool event(QEvent* event) override;
    [[nodiscard]] QSizeF full_size() const override;

public:
    route_chain_view(const user_data::zone_page& zone, const user_data::creature_route& route, const QColor& colour, QWidget* parent = nullptr);

    // the page has so much room for it
    void fit(int room);

    [[nodiscard]] bool can_step(bool nearer) const override;
    void step_zoom(bool nearer, const QPointF& kept) override;
    // 1 for the whole chain in its frame
    [[nodiscard]] double get_zoom() const;

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

    // as they are seen
    [[nodiscard]] std::vector<QRectF> stop_places() const;
    // one on every arrow that is not the only way out of its stop
    [[nodiscard]] std::vector<arrow_label> labels() const;
    // how likely it goes where from the stop, empty for one with a single way out
    [[nodiscard]] const QString& choices_at(std::size_t number) const {
        return stops.at(number).choices;
    }
};

#endif //SETSMITH_ROUTE_CHAIN_VIEW_H
