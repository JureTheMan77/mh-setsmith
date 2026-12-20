#include "details_text.h"

#include <algorithm>
#include <cmath>

#include <QAbstractTextDocumentLayout>
#include <QFontDatabase>

namespace {
    // longer details scroll
    constexpr int MOST_LINES = 8;
}

details_text::details_text(QWidget* parent) : QTextEdit(parent) {
    setReadOnly(true);
    setFrameShape(QFrame::NoFrame);
    setLineWrapMode(QTextEdit::WidgetWidth);
    setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    font.setPointSizeF(std::max(6.0, QWidget::font().pointSizeF() * 0.9));
    setFont(font);
    // the ground of the notice shows through
    setStyleSheet("QTextEdit { background: transparent; }");
    viewport()->setAutoFillBackground(false);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged, this, [this](const QSizeF& size) {
        const int most = fontMetrics().lineSpacing() * MOST_LINES;
        setFixedHeight(std::min(static_cast<int>(std::ceil(size.height())), most) + 2 * frameWidth());
    });
}
