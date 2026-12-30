#include "fight_words.h"

#include <cmath>

#include <QStringList>

using namespace Qt::Literals::StringLiterals;

namespace {
    QString failed_line(const std::map<std::string, std::string>& failed) {
        return failed.size() == 1 ? qtTrId("fights.failed-one").arg(QString::fromStdString(failed.begin()->first))
                                  : qtTrId("fights.failed-many", static_cast<int>(failed.size()));
    }

    QString left_text(const std::chrono::duration<double> left) {
        const double minutes = std::chrono::duration<double, std::ratio<60>>(left).count();
        return minutes < 1 ? qtTrId("fights.last-minute") : qtTrId("fights.minutes-left").arg(static_cast<int>(std::ceil(minutes)));
    }
}

QString fight_line(const fight_view& view) {
    QStringList out;
    switch (view.state) {
    case fight_state::over:
        return {};
    case fight_state::failed:
        return failed_line(view.failed);
    case fight_state::running:
        out.append(qtTrId("fights.running").arg(QString::fromStdString(view.monster)).arg(view.done).arg(view.all));
        break;
    case fight_state::paused:
        out.append(qtTrId("fights.paused").arg(view.done).arg(view.all));
        break;
    case fight_state::no_iso:
        out.append(qtTrId("fights.no-iso").arg(view.done).arg(view.all));
        break;
    }
    if (!view.failed.empty()) {
        out.append(qtTrId("fights.failed-count").arg(view.failed.size()));
    }
    if (view.state == fight_state::running && view.left) {
        out.append(left_text(*view.left));
    }
    return out.join(u", "_s);
}

QString waiting_line(const fight_view& view, const std::string& monster) {
    if (const auto found = view.failed.find(monster); found != view.failed.end()) {
        return failed_line({*found});
    }
    if (view.state != fight_state::running) {
        return fight_line(view);
    }
    const QString name = QString::fromStdString(view.monster);
    return view.piece == 0 ? qtTrId("fights.starting").arg(name) : qtTrId("fights.of-one").arg(name).arg(view.piece).arg(view.pieces);
}
