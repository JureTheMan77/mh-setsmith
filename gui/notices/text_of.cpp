#include "text_of.h"

#include <QString>

#include "notices/problem_of.h"
#include "save_game/save_error.h"
#include "user_data/newer_file_error.h"

namespace {
    QString sentence_of(const notices::problem_kind kind) {
        using enum notices::problem_kind;
        switch (kind) {
        case game_data_damaged: return qtTrId("notice.game-data-damaged");
        case game_data_cannot_open: return qtTrId("notice.game-data-cannot-open");
        case game_data_in_use: return qtTrId("notice.game-data-in-use");
        case game_data_cannot_write: return qtTrId("notice.game-data-cannot-write");
        case game_data_cannot_read: return qtTrId("notice.game-data-cannot-read");
        case saved_data_damaged: return qtTrId("notice.saved-data-damaged");
        case saved_data_cannot_open: return qtTrId("notice.saved-data-cannot-open");
        case saved_data_in_use: return qtTrId("notice.saved-data-in-use");
        case saved_data_cannot_write: return qtTrId("notice.saved-data-cannot-write");
        case saved_data_cannot_read: return qtTrId("notice.saved-data-cannot-read");
        case disk_full: return qtTrId("notice.disk-full");
        case iso_cannot_open: return qtTrId("notice.iso-cannot-open");
        case not_iso: return qtTrId("notice.not-iso");
        case not_fucomplete: return qtTrId("notice.not-fucomplete");
        case import_failed: return qtTrId("notice.import-failed");
        case save_cannot_read: return qtTrId("notice.save-cannot-read");
        case search_failed: break;
        }
        return qtTrId("notice.search-failed");
    }

    QString sentence_of(const save_game::save_error::reason why) {
        using enum save_game::save_error::reason;
        switch (why) {
        case unreadable: return qtTrId("save.cannot-read");
        case not_a_save: return qtTrId("save.not-a-save");
        case damaged: return qtTrId("save.damaged");
        case unknown_equipment: break;
        }
        return qtTrId("save.unknown-equipment");
    }
}

notices::notice_text notices::just(const QString& sentence) {
    return {sentence.toStdString(), ""};
}

notices::notice_text notices::text_of(const problem& one) {
    const QString sentence = sentence_of(one.get_kind());
    return {(one.does_import_help() ? sentence + " " + qtTrId("notice.import-it-again") : sentence).toStdString(), one.get_details()};
}

notices::notice_text notices::text_of(const std::exception& failure, const notice_subject subject, const file_use use) {
    if (const auto* save = dynamic_cast<const save_game::save_error*>(&failure)) {
        return just(sentence_of(save->get_reason()));
    }
    if (const auto* newer = dynamic_cast<const user_data::newer_file_error*>(&failure)) {
        return just(qtTrId("notice.newer-file").arg(newer->get_version()).arg(newer->get_supported()));
    }
    return text_of(problem_of(failure, subject, use));
}
