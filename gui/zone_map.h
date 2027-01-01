//
// The map of a zone with what can be found there, a click on an icon tells which
//

#ifndef SETSMITH_ZONE_MAP_H
#define SETSMITH_ZONE_MAP_H

#include <optional>
#include <set>
#include <utility>
#include <vector>

#include <QIcon>
#include <QImage>
#include <QWidget>

#include "map_mark.h"
#include "map_route.h"
#include "reference/game_picture.h"
#include "route_arrow.h"
#include "sheet_source.h"
#include "zone_view.h"

class zone_map : public QWidget, public sheet_source {
    Q_OBJECT

private:
    struct placed_mark {
        std::size_t number; // of marks
        QRectF place;
    };

    QImage picture;
    std::vector<map_mark> marks;
    std::vector<map_route> routes;
    std::set<std::size_t> hidden_routes;
    QIcon nest;
    std::vector<std::pair<std::size_t, QRectF>> nests; // by the number of the route
    std::set<map_layer> layers;
    std::vector<placed_mark> placed; // of the layers that are shown
    std::optional<int> chosen; // the point
    std::vector<std::size_t> sought; // of marks, in the order of their numbers
    QRectF secret; // on the picture of the game
    double zoom = FITTING_ZOOM; // whole pixels keep the picture sharp
    int wanted_zoom; // 0 as large as it fits
    std::optional<int> room; // the side it may take, nothing before the first fit
    QPointF offset; // of what is shown when the map is larger than its room
    std::optional<QPointF> pressed;
    QPointF offset_at_press;
    bool dragged = false;
    int turned = 0; // of the wheel, a touchpad sends small parts of a step

    [[nodiscard]] QSizeF full_size() const;
    // for the room, whole pixels where there are enough
    [[nodiscard]] double fitting_zoom() const;
    // what is under the point stays there
    void apply_zoom(double new_zoom, const QPointF& kept);
    void move_to(const QPointF& new_offset);
    void place_marks();
    // beside the monsters
    void place_nests();
    [[nodiscard]] int nest_size() const;
    // from 1, nothing for one that is not sought
    [[nodiscard]] std::optional<int> number_of(std::size_t mark) const;
    [[nodiscard]] int icon_size(std::size_t mark) const;
    // the colours of the shown routes that begin there
    [[nodiscard]] std::vector<QColor> starts_at(std::size_t mark) const;
    void draw_mark(QPainter& painter, const placed_mark& one) const;
    // over every icon, in the colour of its frame
    void draw_number(QPainter& painter, const placed_mark& one, int number) const;
    [[nodiscard]] const placed_mark* mark_at(const QPointF& at) const;

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    // with Ctrl, without it the panel scrolls
    void wheelEvent(QWheelEvent* event) override;

public:
    static constexpr int FITTING_ZOOM = 3; // at most, without a choice of the user
    static constexpr int MOST_ZOOM = 8;
    static constexpr int MOST_ROOM = 640; // on every page, what is nearer is pulled around in it

    zone_map(const user_data::game_picture& picture, std::vector<map_mark> marks, const zone_view& view, QWidget* parent);

    // the game has no drawing of the secret area, a frame with its name stands for it; an empty one draws nothing
    void frame_secret(const QRectF& place);

    [[nodiscard]] const QRectF& get_secret() const {
        return secret;
    }

    // under the icons; the icon marks where one of the monsters sleeps
    void show_routes(std::vector<map_route> new_routes, const QIcon& nest_icon);

    // by its place in the list
    void show_route(std::size_t number, bool shown);

    [[nodiscard]] const std::vector<map_route>& get_routes() const {
        return routes;
    }

    // the monsters that stand where a route begins, by its place in the list; none for a hidden one
    [[nodiscard]] std::vector<std::vector<QRectF>> start_places() const;

    // where the signs of the nests are
    [[nodiscard]] std::vector<QRectF> nest_places() const;

    // the chances on the arrows of the shown routes
    [[nodiscard]] std::vector<arrow_label> route_labels() const;

    void show_layer(map_layer which, bool shown);

    [[nodiscard]] bool has_layer(map_layer which) const;

    // the frame around a point, nothing takes it away
    void choose(std::optional<int> point_id);

    // the marks with these places in the list get numbers from 1 and the others pale, all are alike again without any
    void seek(std::vector<std::size_t> wanted);

    // of the marks that are sought and shown, by their numbers
    [[nodiscard]] std::vector<QRectF> sought_places() const;

    [[nodiscard]] std::optional<std::pair<shown_sheet, QRect>> sheet_at(const QPoint& at) const override;

    // as large as the width allows, up to MOST_ROOM
    void fit(int width);

    // a whole step nearer or farther
    void step_zoom(bool nearer, const QPointF& kept);

    [[nodiscard]] bool can_step(bool nearer) const;

    [[nodiscard]] double get_zoom() const {
        return zoom;
    }

    // where the icon of a shown mark is
    [[nodiscard]] std::optional<QRectF> place_of(map_layer layer, int id) const;

    [[nodiscard]] std::size_t shown_marks() const {
        return placed.size();
    }

    [[nodiscard]] QSize sizeHint() const override;

Q_SIGNALS:
    void point_clicked(int point_id);
    void creature_clicked(int creature_id);
    void zoom_chosen(int zoom);
    // also when the room is another
    void zoom_changed();
};

#endif //SETSMITH_ZONE_MAP_H
