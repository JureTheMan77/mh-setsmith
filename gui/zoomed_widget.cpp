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
}

zoomed_widget::zoomed_widget(QWidget* parent)
    : QWidget(parent), farther(new zoom_button(false, "zoom_out", qtTrId("zone.zoom-out"), this)), nearer(new zoom_button(true, "zoom_in", qtTrId("zone.zoom-in"), this)) {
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
}

void zoomed_widget::renew_buttons() {
    farther->setEnabled(can_step(false));
    nearer->setEnabled(can_step(true));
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
