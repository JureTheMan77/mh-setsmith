#include "have_label.h"

#include <algorithm>
#include <utility>

#include <QFontMetrics>
#include <QSpinBox>
#include <QStyle>
#include <QStyleOptionSpinBox>

#include "owned_item.h"

using namespace Qt::Literals::StringLiterals;

have_label::have_label(const QString& text, QString prefix, const int have, const int need, const int lowest, QWidget* parent)
    : edit_label(text, parent), prefix(std::move(prefix)), have(have), need(need), lowest(lowest) {
    setToolTip("Change how many you have");
    keep_room_for_box();
}

QSpinBox* have_label::new_box(QWidget* parent) const {
    auto* made = new QSpinBox(parent);
    made->setObjectName("have_box");
    made->setAccessibleName(text());
    made->setRange(lowest, HIGHEST_COUNT);
    made->setValue(have);
    made->setPrefix(prefix);
    made->setSuffix(u"/%1"_s.arg(need));
    made->adjustSize();
    // the size for the highest count would cover the next item, so the text of now with a digit of room
    QStyleOptionSpinBox option;
    option.initFrom(made);
    option.rect = made->rect();
    option.subControls = QStyle::SC_All;
    option.buttonSymbols = made->buttonSymbols();
    option.frame = made->hasFrame();
    const QRect field = made->style()->subControlRect(QStyle::CC_SpinBox, &option, QStyle::SC_SpinBoxEditField, made);
    made->resize(std::min(made->width(), made->width() - field.width() + made->fontMetrics().horizontalAdvance(made->text() + "0")), made->height());
    return made;
}

QString have_label::before_number() const {
    return prefix;
}

QString have_label::number() const {
    return QString::number(have);
}

void have_label::take(const int typed, bool) {
    if (typed != have) {
        Q_EMIT have_changed(typed);
    }
}
