#include "cost_text.h"

#include <QLocale>
#include <QStringList>

using namespace Qt::Literals::StringLiterals;

QString money_text(const std::uint64_t value) {
    return QLocale().toString(static_cast<qulonglong>(value)) + "z";
}

QString money_tone(const std::uint64_t money, const std::uint64_t total, const bool price_unknown) {
    if (money < total) {
        return u"bad"_s;
    }
    return price_unknown ? QString() : u"good"_s;
}

QString need_text(const user_data::material_need& material, const bool mark_covered) {
    return u"%1 %2/%3%4"_s
        .arg(QString::fromStdString(material.get_name()))
        .arg(material.get_have())
        .arg(material.get_need())
        .arg(mark_covered && material.is_covered() ? " ✓" : "");
}

QString needs_text(const std::vector<user_data::material_need>& materials, const bool mark_covered) {
    QStringList parts;
    for (const user_data::material_need& material : materials) {
        parts.append(need_text(material, mark_covered));
    }
    return parts.isEmpty() ? u"–"_s : parts.join(" · ");
}
