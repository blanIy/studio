#pragma once
#include <string_view>
#include <string>

#include <QDate>
#include <QString>

#include "DateTime.h"
#include "User.h"

class OrderItem;
class Session;
class Studio;

// Единое место, где данные ядра превращаются в текст интерфейса.
namespace Format {

QString ru(const char* utf8);
QString qs(std::string_view s);
std::string std8(const QString& s);

QString money(double value);  // единственный форматтер денег (валюта из Branding.h)
QString dateTime(const DateTime& dt);
QString dateOnly(const DateTime& dt);
QString timeOnly(const DateTime& dt);
QString hours(double h);
QString percent(double p);
QString minutes(long long m);  // «3 ч 30 мин»
QString roleName(Role role);

DateTime fromQDate(const QDate& d, int minuteOfDay = 0);
QDate toQDate(const DateTime& dt);

QString clientName(const Studio& st, int id);
QString engineerName(const Studio& st, int id);
QString roomName(const Studio& st, int id);
QString producerName(const Studio& st, int id);
QString projectTitle(const Studio& st, int id);

QString itemTitle(const OrderItem& item);               // «Услуга — тариф»
QString itemDetails(const Studio& st, const OrderItem& item);  // время, зал, треки, формат
QString sessionTitle(const Session& s);

}  // namespace Format
