//
// The map of a zone with what can be found there, a click on an icon tells which
//

#ifndef SETSMITH_ZONE_MAP_H
#define SETSMITH_ZONE_MAP_H

#include <optional>
#include <set>
#include <vector>

#include <QImage>
#include <QWidget>

#include "map_mark.h"
#include "reference/zone_picture.h"

class zone_map : public QWidget {
    Q_OBJECT

private:
    struct placed_mark {
        std::size_t number; // of marks
        QRectF place;
    };

    QImage picture;
    std::vector<map_mark> marks;
    std::set<map_layer> layers;
    std::vector<placed_mark> placed; // of the layers that are shown
    std::optional<int> chosen; // the point
    QRectF secret; // on the picture of the game
    double zoom = MOST_ZOOM; // whole pixels keep the picture sharp

    void place_marks();
    [[nodiscard]] const placed_mark* mark_at(const QPointF& at) const;

protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

public:
    static constexpr int MOST_ZOOM = 3;

    zone_map(const user_data::zone_picture& picture, std::vector<map_mark> marks, std::set<map_layer> layers, QWidget* parent);

    // the game has no drawing of the secret area, a frame with its name stands for it; an empty one draws nothing
    void frame_secret(const QRectF& place);

    [[nodiscard]] const QRectF& get_secret() const {
        return secret;
    }

    void show_layer(map_layer which, bool shown);

    // the frame around a point, nothing takes it away
    void choose(std::optional<int> point_id);

    // as large as the width allows
    void fit(int width);

    // where the icon of a shown mark is
    [[nodiscard]] std::optional<QRectF> place_of(map_layer layer, int id) const;

    [[nodiscard]] std::size_t shown_marks() const {
        return placed.size();
    }

    [[nodiscard]] QSize sizeHint() const override;

Q_SIGNALS:
    void point_clicked(int point_id);
    void creature_clicked(int creature_id);
};

#endif //SETSMITH_ZONE_MAP_H
