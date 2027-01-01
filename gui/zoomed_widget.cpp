#include "zoomed_widget.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QToolButton>
#include <QWheelEvent>

namespace {
    // the grounds under it are dark in every theme
    constexpr QColor GROUND(20, 22, 26, 225);
    constexpr QColor HOVERED(64, 70, 80, 235);
    constexpr QColor SIGN(240, 240, 240);
    constexpr QColor EDGE(130, 136, 146);
    constexpr double PALE = 0.45; // where it goes no farther
    constexpr int CORNER = 4;
    constexpr double ARM = 5.5; // of the sign
    constexpr int WHEEL_STEP = 120;

    class zoom_button : public QToolButton {
    private:
        bool is_plus;

    protected:
        void paintEvent(QPaintEvent*) override {
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setOpacity(isEnabled() ? 1 : PALE);
            painter.setBrush(isEnabled() && (underMouse() || isDown()) ? HOVERED : GROUND);
            painter.setPen(hasFocus() ? QPen(palette().color(QPalette::Highlight), 2) : QPen(EDGE, 1));
            painter.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), CORNER, CORNER);
            painter.setPen(QPen(SIGN, 2, Qt::SolidLine, Qt::FlatCap));
            const QPointF middle = QRectF(rect()).center();
            painter.drawLine(middle - QPointF(ARM, 0), middle + QPointF(ARM, 0));
            if (is_plus) {
                painter.drawLine(middle - QPointF(0, ARM), middle + QPointF(0, ARM));
            }
        }

    public:
        zoom_button(const bool is_plus, const QString& name, const QString& tip, QWidget* parent) : QToolButton(parent), is_plus(is_plus) {
            setObjectName(name);
            setToolTip(tip);
            setAccessibleName(tip);
            setCursor(Qt::ArrowCursor);
            setFixedSize(zoomed_widget::BUTTON, zoomed_widget::BUTTON);
        }
    };

    class frame_grip : public QWidget {
    private:
        zoomed_widget* of;
        std::optional<QPointF> pressed; // on the screen, the page may scroll under the mouse
        QSize size_at_press;

    protected:
        void paintEvent(QPaintEvent*) override {
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing);
            // the picture of a zone under it has any colour
            for (const auto& [colour, wide] : {std::pair(GROUND, 3.5), std::pair(underMouse() || pressed ? SIGN : EDGE, 1.5)}) {
                painter.setPen(QPen(colour, wide, Qt::SolidLine, Qt::RoundCap));
                for (const int from : {4, 9}) {
                    painter.drawLine(QPointF(from, height() - 3), QPointF(width() - 3, from));
                }
            }
        }

        void mousePressEvent(QMouseEvent* event) override {
            if (event->button() == Qt::LeftButton) {
                pressed = event->globalPosition();
                size_at_press = of->size();
            }
        }

        void mouseMoveEvent(QMouseEvent* event) override {
            if (pressed) {
                const QPoint way = (event->globalPosition() - *pressed).toPoint();
                of->stretch(size_at_press + QSize(way.x(), way.y()));
            }
        }

        void mouseReleaseEvent(QMouseEvent* event) override {
            if (event->button() == Qt::LeftButton) {
                pressed.reset();
                update();
            }
        }

        void mouseDoubleClickEvent(QMouseEvent* event) override {
            if (event->button() == Qt::LeftButton) {
                of->stretch(std::nullopt);
            }
        }

    public:
        explicit frame_grip(zoomed_widget* of) : QWidget(of), of(of) {
            setObjectName("frame_grip");
            setToolTip(qtTrId("zone.stretch"));
            setCursor(Qt::SizeFDiagCursor);
            setAttribute(Qt::WA_Hover);
            setFixedSize(zoomed_widget::GRIP, zoomed_widget::GRIP);
        }
    };
}

zoomed_widget::zoomed_widget(QWidget* parent)
    : QWidget(parent), farther(new zoom_button(false, "zoom_out", qtTrId("zone.zoom-out"), this)), nearer(new zoom_button(true, "zoom_in", qtTrId("zone.zoom-in"), this)), grip(new frame_grip(this)) {
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    const auto step = [this](const bool is_nearer) { step_zoom(is_nearer, QRectF(rect()).center()); };
    connect(farther, &QToolButton::clicked, this, [step] { step(false); });
    connect(nearer, &QToolButton::clicked, this, [step] { step(true); });
}

QRect zoomed_widget::buttons_place() const {
    return {width() - BUTTON_GAP - BUTTON, BUTTON_GAP, BUTTON, 2 * BUTTON + BUTTON_GAP};
}

void zoomed_widget::place_buttons() {
    const QRect place = buttons_place();
    nearer->move(place.topLeft());
    farther->move(place.left(), place.top() + BUTTON + BUTTON_GAP);
    grip->move(width() - GRIP, height() - GRIP);
}

void zoomed_widget::renew_buttons() {
    farther->setEnabled(can_step(false));
    nearer->setEnabled(can_step(true));
}

void zoomed_widget::fit(const int new_room) {
    if (new_room != room) {
        room = new_room;
        take_frame();
    }
}

void zoomed_widget::set_frame(const std::optional<QSize>& frame) {
    chosen_frame = frame;
    take_frame();
}

void zoomed_widget::stretch(const std::optional<QSize>& wanted) {
    const std::optional<QSize> frame = wanted ? std::optional(wanted->expandedTo(LEAST_FRAME).boundedTo({room > 0 ? room : QWIDGETSIZE_MAX, MOST_HEIGHT})) : std::nullopt;
    if (frame != chosen_frame) {
        set_frame(frame);
        Q_EMIT frame_chosen(frame);
    }
}

bool zoomed_widget::is_pulled() const {
    return full_size().width() > width() || full_size().height() > height();
}

void zoomed_widget::move_to(const QPointF& new_offset) {
    // whole pixels keep the icons sharp, what is smaller than its room is in the middle of it
    const auto inside = [](const double wanted, const double most) { return most < 0 ? std::ceil(most / 2) : std::clamp(std::round(wanted), 0.0, std::floor(most)); };
    const QSizeF most = full_size() - QSizeF(size());
    offset = {inside(new_offset.x(), most.width()), inside(new_offset.y(), most.height())};
    update();
}

bool zoomed_widget::is_link(const QPointF&) const {
    return false;
}

void zoomed_widget::click_at(const QPointF&) {
}

void zoomed_widget::mouseMoveEvent(QMouseEvent* event) {
    const bool larger = is_pulled();
    if (pressed && larger && (dragged || (event->position() - *pressed).manhattanLength() >= QApplication::startDragDistance())) {
        dragged = true;
        setCursor(Qt::ClosedHandCursor);
        move_to(offset_at_press - (event->position() - *pressed));
        return;
    }
    setCursor(is_link(event->position()) ? Qt::PointingHandCursor : larger ? Qt::OpenHandCursor : Qt::ArrowCursor);
}

void zoomed_widget::mousePressEvent(QMouseEvent* event) {
    event->setAccepted(event->button() == Qt::LeftButton);
    if (event->button() == Qt::LeftButton) {
        pressed = event->position();
        offset_at_press = offset;
        dragged = false;
    }
}

void zoomed_widget::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) {
        return;
    }
    pressed.reset();
    if (std::exchange(dragged, false)) {
        setCursor(Qt::OpenHandCursor);
        return;
    }
    click_at(event->position());
}

void zoomed_widget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    place_buttons();
}

void zoomed_widget::wheelEvent(QWheelEvent* event) {
    if (!event->modifiers().testFlag(Qt::ControlModifier)) {
        event->ignore();
        return;
    }
    turned += event->angleDelta().y();
    for (; std::abs(turned) >= WHEEL_STEP; turned -= turned > 0 ? WHEEL_STEP : -WHEEL_STEP) {
        step_zoom(turned > 0, event->position());
    }
    event->accept();
}
