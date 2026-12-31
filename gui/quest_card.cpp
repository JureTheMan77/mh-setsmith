#include "quest_card.h"

#include <algorithm>

#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>

#include "rank_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    // all places are of the screen of the game, 480 by 272, see 0x09A87B20 and 0x09A88870 of its lobby_task.ovl
    constexpr QRectF CARD(232, 32, 240, 238);
    constexpr QRectF BAR(244, 250, 214, 14);
    constexpr QRectF ZONE_SIGN(342, 124, 114, 114);
    constexpr QPointF UPPER_SIGNS(255, 40);
    constexpr QPointF LOWER_SIGNS(253, 240);
    constexpr int SIGNS = 8;
    constexpr double SIGN_STEP = 25;
    constexpr double SIGN_SIZE = 20;
    constexpr double SIGN_OPACITY = 0.5;
    constexpr QColor BAR_COLOUR(0, 0, 0, 128);
    constexpr double LEFT = 244;
    constexpr double VALUES = 328;
    constexpr double WIDE_LINE = 16;
    constexpr double TEXT_LINE = 14;
    // between two pages
    constexpr double PAGE_GAP = 8;
    // a quest of the village has stars only, elsewhere the ones above 8 are of G rank
    constexpr int G_STARS = 8;

    constexpr QColor WHITE(255, 255, 255);
    constexpr QColor SHADOW(0, 0, 0);
    constexpr QColor RED(255, 67, 93);
    constexpr QColor GREEN(86, 255, 86);
    constexpr QColor YELLOW(255, 255, 80);
    constexpr QColor ORANGE(255, 164, 97);
    constexpr QColor PINK(255, 132, 255);

    QColor type_colour(const user_data::quest_type type) {
        using enum user_data::quest_type;
        switch (type) {
            case slaying: return RED;
            case gathering: return GREEN;
            case special: return PINK;
            case treasure: return YELLOW;
            case hunting:
            case epic: return WHITE;
        }
        return WHITE;
    }

    std::vector<const char*> sign_names(const user_data::quest_type type) {
        using enum user_data::quest_type;
        switch (type) {
            case slaying: return {"slaying"};
            case gathering: return {"gathering"};
            case special: return {"special"};
            case treasure: return {"treasure"};
            case hunting:
            case epic: return {"hunting", "hunting_other"};
        }
        return {};
    }

    QImage image_of(const user_data::game_picture& picture) {
        return QImage(reinterpret_cast<const uchar*>(picture.get_pixels().data()), picture.get_width(), picture.get_height(), 4 * picture.get_width(), QImage::Format_RGBA8888).copy();
    }

    std::string stars_of(const user_data::quest_sign& sign) {
        using enum user_data::quest_giver;
        const bool g_rank = sign.get_giver() != village && sign.get_giver() != nekoht && sign.get_stars() > G_STARS;
        return (g_rank ? u"G"_s : QString()).append(QString(u'★').repeated(g_rank ? sign.get_stars() - G_STARS : sign.get_stars())).toStdString();
    }

    std::string money(const int zenny) {
        return std::to_string(zenny) + "z";
    }

    // the room of a line on the card
    double room_of(const QPointF& at, const bool centred) {
        return centred ? BAR.width() : BAR.right() - at.x();
    }
}

quest_card::quest_card(const user_data::reference_book& book, const int number, const bool cleared, QWidget* parent) : QWidget(parent), parchment(image_of(book.card_picture("parchment"))) {
    const user_data::quest_page& quest = book.quest(number);
    const user_data::zone_page& zone = book.zone(quest.get_zone_id());
    const user_data::quest_texts& texts = quest.get_texts();
    const user_data::quest_terms& terms = quest.get_terms();
    zone_sign = image_of(book.card_picture(zone.get_card_sign()));
    for (const char* const name : sign_names(quest.get_type())) {
        type_signs.push_back(image_of(book.card_picture(name)));
    }
    write_heads(quest, cleared);
    write(0, {LEFT, 82}, qtTrId("card.reward"), {VALUES, 82}, money(terms.get_reward()));
    write(0, {LEFT, 98}, qtTrId("card.fee"), {VALUES, 98}, money(terms.get_fee()));
    write(0, {LEFT, 116}, qtTrId("card.time"), {VALUES, 116}, qtTrId("card.minutes").arg(terms.get_minutes()).toStdString());
    write(0, {LEFT, 132}, qtTrId("card.zone"), {VALUES, 132}, zone.get_name());
    write(0, {LEFT, 150}, qtTrId("card.monsters"), {LEFT, 166}, texts.get_monsters(), WIDE_LINE);
    write(0, {LEFT, 200}, qtTrId("card.conditions"), {LEFT, 216}, terms.get_requirement().empty() ? qtTrId("quest.no").toStdString() : terms.get_requirement(), WIDE_LINE);
    write(1, {LEFT, 82}, qtTrId("card.level"), {VALUES, 82}, stars_of(quest.get_sign()));
    write(1, {LEFT, 98}, qtTrId("card.goal"), {LEFT, 114}, texts.get_goal(), WIDE_LINE);
    write(1, {LEFT, 146}, qtTrId("card.failure"), {LEFT, 162}, texts.get_failure(), WIDE_LINE);
    write(2, {LEFT, 82}, qtTrId("card.client"), {300, 82}, texts.get_client());
    write(2, {LEFT, 98}, qtTrId("card.details"), {LEFT, 114}, texts.get_description(), WIDE_LINE);
    setObjectName("quest_card");
    // light letters on parchment
    QFont medium = font();
    medium.setWeight(QFont::Medium);
    setFont(medium);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    fit(0);
}

void quest_card::write_heads(const user_data::quest_page& quest, const bool cleared) {
    for (int page = 0; page < PAGES; page++) {
        std::vector<card_text>& to = pages.at(static_cast<std::size_t>(page));
        if (cleared) {
            to.push_back({{240, 42}, qtTrId("card.cleared"), YELLOW});
        }
        to.push_back({{CARD.center().x(), 42}, rank_words::type_name(quest.get_type()), type_colour(quest.get_type()), TEXT_LINE, true});
        to.push_back({{CARD.center().x(), 62}, QString::fromStdString(quest.get_texts().get_name()), WHITE, TEXT_LINE, true});
        to.push_back({BAR.topLeft(), qtTrId("card.title"), ORANGE});
        to.push_back({{410, 250}, u"%1/%2"_s.arg(page + 1).arg(PAGES), ORANGE});
    }
    lines << rank_words::type_name(quest.get_type());
}

void quest_card::write(const int page, const QPointF& at, const QString& name, const QPointF& value_at, const std::string& value, const double line) {
    std::vector<card_text>& to = pages.at(static_cast<std::size_t>(page));
    const QString words = QString::fromStdString(value).trimmed();
    to.push_back({at, name, ORANGE});
    to.push_back({value_at, words, WHITE, line});
    lines << name + u' ' + QString(words).replace(u'\n', u' ');
}

double quest_card::natural_zoom() const {
    return QFontMetricsF(font()).height() / TEXT_LINE;
}

void quest_card::fit(const int width) {
    const double natural = natural_zoom();
    shown = std::clamp(static_cast<int>((width + PAGE_GAP) / (CARD.width() * natural + PAGE_GAP)), 1, PAGES);
    // a panel narrower than a page makes it smaller with its text
    zoom = width > 0 ? std::min(natural, width / CARD.width()) : natural;
    first = std::min(first, PAGES - shown);
    setFixedSize(qRound(shown * CARD.width() * zoom + (shown - 1) * PAGE_GAP), qRound(CARD.height() * zoom));
    setCursor(shown < PAGES ? Qt::PointingHandCursor : Qt::ArrowCursor);
    update();
}

bool quest_card::can_turn(const int by) const {
    return first + by >= 0 && first + by + shown <= PAGES;
}

void quest_card::turn(const int by) {
    if (by != 0 && can_turn(by)) {
        first += by;
        update();
        Q_EMIT turned();
    }
}

void quest_card::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint())) {
        turn(can_turn(1) ? 1 : -first);
    }
}

void quest_card::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    for (int place = 0; place < shown; place++) {
        painter.save();
        painter.translate(place * (CARD.width() * zoom + PAGE_GAP), 0);
        draw_page(painter, first + place);
        painter.restore();
    }
}

void quest_card::draw_page(QPainter& painter, const int page) const {
    const auto on_card = [this](const QRectF& place) { return QRectF((place.topLeft() - CARD.topLeft()) * zoom, place.size() * zoom); };
    painter.drawImage(on_card(CARD), parchment);
    painter.setOpacity(SIGN_OPACITY);
    for (int number = 0; number < SIGNS; number++) {
        for (const QPointF& start : {UPPER_SIGNS, LOWER_SIGNS}) {
            painter.drawImage(on_card({start + QPointF(number * SIGN_STEP, 0), QSizeF(SIGN_SIZE, SIGN_SIZE)}), type_signs.at(static_cast<std::size_t>(number) % type_signs.size()));
        }
    }
    painter.drawImage(on_card(ZONE_SIGN), zone_sign);
    painter.setOpacity(1);
    painter.fillRect(on_card(BAR), BAR_COLOUR);
    for (const card_text& text : pages.at(static_cast<std::size_t>(page))) {
        draw_text(painter, text);
    }
}

void quest_card::draw_text(QPainter& painter, const card_text& text) const {
    QFont small = font();
    small.setPixelSize(std::max(1, qRound(QFontInfo(font()).pixelSize() * zoom / natural_zoom())));
    const QFontMetricsF metrics(small, this);
    const double room = room_of(text.at, text.centred) * zoom;
    double top = (text.at.y() - CARD.top()) * zoom;
    for (const QString& line : text.words.split(u'\n')) {
        const double width = metrics.horizontalAdvance(line);
        const double kept = std::min(1.0, room / std::max(1.0, width));
        painter.save();
        painter.setFont(small);
        painter.translate((text.at.x() - CARD.left()) * zoom - (text.centred ? kept * width / 2 : 0), top + metrics.ascent());
        painter.scale(kept, 1);
        painter.setPen(SHADOW);
        painter.drawText(QPointF(1, 1), line);
        painter.setPen(text.colour);
        painter.drawText(QPointF(0, 0), line);
        painter.restore();
        top += text.line * zoom;
    }
}

double quest_card::narrowest_text() const {
    const QFontMetricsF metrics(font(), this);
    double out = 1;
    for (const std::vector<card_text>& page : pages) {
        for (const card_text& text : page) {
            for (const QString& line : text.words.split(u'\n')) {
                out = std::min(out, room_of(text.at, text.centred) * natural_zoom() / std::max(1.0, metrics.horizontalAdvance(line)));
            }
        }
    }
    return out;
}
