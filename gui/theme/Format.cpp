#include "Format.h"

#include <string_view>
#include <QLocale>

#include "Branding.h"
#include "Order.h"
#include "Session.h"
#include "Studio.h"

namespace Format {

QString ru(const char* utf8) {
    return QString::fromUtf8(utf8);
}

QString qs(std::string_view s) {
    return QString::fromUtf8(s.data(), static_cast<int>(s.size()));
}

std::string std8(const QString& s) {
    const QByteArray bytes = s.toUtf8();
    return std::string(bytes.constData(), static_cast<std::size_t>(bytes.size()));
}

QString money(double value) {
    const QString code = QString::fromUtf8(branding::kCurrencyCode.data(), static_cast<int>(branding::kCurrencyCode.size()));
    return QStringLiteral("%1 %2").arg(QLocale(QLocale::Russian).toString(value, 'f', 2), code);
}

QString dateTime(const DateTime& dt) {
    return dateOnly(dt) + QLatin1Char(' ') + timeOnly(dt);
}

QString dateOnly(const DateTime& dt) {
    return QStringLiteral("%1.%2.%3").arg(dt.day(), 2, 10, QLatin1Char('0')).arg(dt.month(), 2, 10, QLatin1Char('0')).arg(dt.year());
}

QString timeOnly(const DateTime& dt) {
    const int m = dt.minuteOfDay();
    return QStringLiteral("%1:%2").arg(m / 60, 2, 10, QLatin1Char('0')).arg(m % 60, 2, 10, QLatin1Char('0'));
}

QString hours(double h) {
    return ru("%1 ч").arg(QLocale(QLocale::Russian).toString(h, 'f', h == static_cast<int>(h) ? 0 : 1));
}

QString percent(double p) {
    return QStringLiteral("%1%").arg(QLocale(QLocale::Russian).toString(p, 'f', p == static_cast<int>(p) ? 0 : 1));
}

QString minutes(long long m) {
    const long long h = m / 60;
    const long long rest = m % 60;
    if (h == 0) return ru("%1 мин").arg(rest);
    if (rest == 0) return ru("%1 ч").arg(h);
    return ru("%1 ч %2 мин").arg(h).arg(rest);
}

QString roleName(Role role) {
    return qs(roleLabel(role));
}

DateTime fromQDate(const QDate& d, int minuteOfDay) {
    return DateTime(d.year(), d.month(), d.day(), minuteOfDay / 60, minuteOfDay % 60);
}

QDate toQDate(const DateTime& dt) {
    return QDate(dt.year(), dt.month(), dt.day());
}

QString clientName(const Studio& st, int id) {
    const Client* c = st.queries().clients().find(id);
    return c ? qs(c->getName()) : ru("Клиент #%1").arg(id);
}

QString engineerName(const Studio& st, int id) {
    if (id == 0) return ru("не назначен");
    const SoundEngineer* e = st.queries().engineers().find(id);
    return e ? qs(e->getName()) : ru("Звукорежиссёр #%1").arg(id);
}

QString roomName(const Studio& st, int id) {
    const StudioRoom* r = st.queries().rooms().find(id);
    return r ? qs(r->getName()) : ru("Зал #%1").arg(id);
}

QString producerName(const Studio& st, int id) {
    if (id == 0) return ru("без продюсера");
    const Producer* p = st.queries().producers().find(id);
    return p ? qs(p->getName()) : ru("Продюсер #%1").arg(id);
}

QString projectTitle(const Studio& st, int id) {
    if (id == 0) return ru("без проекта");
    const Project* p = st.queries().projects().find(id);
    return p ? qs(p->getTitle()) : ru("Проект #%1").arg(id);
}

QString itemTitle(const OrderItem& item) {
    const OrderItemData& d = item.data();
    if (d.tariffName.empty()) return qs(d.serviceName);
    return QStringLiteral("%1 — %2").arg(qs(d.serviceName), qs(d.tariffName));
}

QString itemDetails(const Studio& st, const OrderItem& item) {
    const OrderItemData& d = item.data();
    QStringList parts;
    if (d.hasSlot) {
        parts << dateTime(d.slotStart);
        if (d.params.roomId != 0) parts << roomName(st, d.params.roomId);
    }
    if (d.params.hours > 0.0) parts << hours(d.params.hours);
    if (d.params.tracksCount > 0) {
        parts << ru("треков: %1").arg(d.params.tracksCount);
        parts << (d.params.online ? ru("онлайн") : ru("в студии"));
    }
    if (const std::string title = item.detail(DetailKey::kTrackTitle); !title.empty()) parts << ru("«%1»").arg(qs(title));
    if (const std::string release = item.detail(DetailKey::kReleaseTitle); !release.empty()) parts << ru("релиз «%1»").arg(qs(release));
    if (!d.files.empty()) parts << ru("файлов: %1").arg(d.files.size());
    for (const auto* key : {DetailKey::kGenre, DetailKey::kMood, DetailKey::kComment}) {
        const auto value = item.detail(key);
        if (!value.empty()) parts << qs(value);
    }
    if (parts.isEmpty()) return ru("Не указаны");
    return parts.join(ru(" · "));
}

QString sessionTitle(const Session& s) {
    return QStringLiteral("%1 #%2").arg(qs(s.typeName())).arg(s.getId());
}

}  // namespace Format
