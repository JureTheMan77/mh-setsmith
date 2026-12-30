#include "fight_strip.h"

#include <algorithm>
#include <initializer_list>
#include <utility>

#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>

#include "card_colours.h"
#include "elided_label.h"
#include "fight_words.h"

namespace {
    constexpr int PICTURE = 24;
    constexpr int BAR_WIDTH = 200;
    constexpr int STEPS = 1000; // finer than the monsters, whose fights are parts of a step

    // the text and the icon of the button in every state
    std::pair<QString, QString> action_of(const fight_state state) {
        switch (state) {
        case fight_state::paused: return {qtTrId("fights.resume"), "media-playback-start"};
        case fight_state::no_iso: return {qtTrId("import.choose-iso"), "document-open"};
        case fight_state::failed: return {qtTrId("fights.try-again"), "view-refresh"};
        case fight_state::running:
        case fight_state::over: break;
        }
        return {qtTrId("fights.pause"), "media-playback-pause"};
    }
}

fight_strip::fight_strip(QWidget* parent)
    : QWidget(parent), picture(new QLabel(this)), line(new elided_label(this)), bar(new QProgressBar(this)), details(new QPushButton(this)), action(new QPushButton(this)) {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    picture->setObjectName("fight_picture");
    line->setObjectName("fight_line");
    line->setTextFormat(Qt::PlainText);
    bar->setObjectName("fight_progress");
    bar->setRange(0, STEPS);
    bar->setTextVisible(false);
    bar->setFixedWidth(BAR_WIDTH);
    details->setObjectName("fight_details");
    details->setCheckable(true);
    action->setObjectName("fight_action");
    layout->addWidget(picture);
    layout->addWidget(line, 1);
    layout->addWidget(bar);
    layout->addWidget(details);
    layout->addWidget(action);
    // the row stays as it is when a button changes its word
    const auto widest = [](QPushButton* button, const std::initializer_list<QString> words) {
        int width = 0;
        for (const QString& word : words) {
            button->setText(word);
            width = std::max(width, button->sizeHint().width());
        }
        button->setMinimumWidth(width);
    };
    widest(details, {qtTrId("notice.hide-details"), qtTrId("fights.show-details")});
    action->setIcon(QIcon::fromTheme(action_of(fight_state::running).second));
    widest(action, {action_of(fight_state::running).first, action_of(fight_state::paused).first});
    connect(details, &QPushButton::toggled, this, [this](const bool open) {
        details->setText(open ? qtTrId("notice.hide-details") : qtTrId("fights.show-details"));
        Q_EMIT details_toggled();
    });
    connect(action, &QPushButton::clicked, this, &fight_strip::act);
    hide();
}

void fight_strip::show_view(const fight_view& view, const QIcon& monster) {
    state = view.state;
    setVisible(state != fight_state::over);
    if (state == fight_state::over) {
        return;
    }
    line->setText(fight_line(view));
    picture->setVisible(state == fight_state::running);
    if (state == fight_state::running) {
        picture->setPixmap(monster.pixmap(QSize(PICTURE, PICTURE), devicePixelRatioF()));
    }
    const double part = view.pieces > 0 ? static_cast<double>(view.piece) / view.pieces : 0;
    bar->setValue(static_cast<int>((static_cast<double>(view.done) + part) * STEPS / static_cast<double>(view.all)));
    bar->setVisible(state == fight_state::running || state == fight_state::paused);
    // grey while nothing runs
    bar->setEnabled(state == fight_state::running);
    // the other colours stay those of the window
    QPalette colours;
    if (state != fight_state::running) {
        colours.setColor(QPalette::Highlight, blended(palette().color(QPalette::Window), palette().color(QPalette::WindowText), 0.4));
    }
    bar->setPalette(colours);
    details->setVisible(state != fight_state::no_iso);
    const auto [word, icon] = action_of(state);
    if (action->text() != word) {
        action->setText(word);
        action->setIcon(QIcon::fromTheme(icon));
    }
    set_import_enabled(can_import);
}

void fight_strip::set_import_enabled(const bool enabled) {
    can_import = enabled;
    action->setEnabled(state != fight_state::no_iso || can_import);
}

bool fight_strip::wants_details() const {
    return details->isChecked() && state != fight_state::over && state != fight_state::no_iso;
}

void fight_strip::act() {
    switch (state) {
    case fight_state::running:
        Q_EMIT pause_requested();
        break;
    case fight_state::paused:
        Q_EMIT resume_requested();
        break;
    case fight_state::no_iso:
        Q_EMIT iso_requested();
        break;
    case fight_state::failed:
        Q_EMIT retry_requested();
        break;
    case fight_state::over:
        break;
    }
}
