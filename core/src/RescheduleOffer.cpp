#include "RescheduleOffer.h"

#include <string_view>
#include <format>
#include <ostream>

#include "Exceptions.h"
#include "Order.h"
#include "Utils.h"

namespace {

OfferOption parseOfferOption(std::string_view text) {
    const auto at = text.find('@');
    if (at == std::string_view::npos) throw ValidationException("вариант предложения повреждён");
    OfferOption option;
    option.roomId = util::parseInt(std::string(text.substr(0, at)), "зал");
    option.start = DateTime::parse(std::string(text.substr(at + 1)));
    return option;
}

}  // namespace

std::string toString(OfferStatus s) {
    switch (s) {
        using enum OfferStatus;
        case OPEN: return "OPEN";
        case ACCEPTED: return "ACCEPTED";
        case REFUNDED: return "REFUNDED";
        case EXPIRED: return "EXPIRED";
    }
    return "?";
}

std::string offerStatusLabel(OfferStatus s) {
    switch (s) {
        using enum OfferStatus;
        case OPEN: return "Ждёт ответа";
        case ACCEPTED: return "Принято новое время";
        case REFUNDED: return "Возврат денег";
        case EXPIRED: return "Истекло";
    }
    return "?";
}

OfferStatus offerStatusFromString(const std::string& s) {
    using enum OfferStatus;
    for (auto v : {OPEN, ACCEPTED, REFUNDED, EXPIRED})
        if (toString(v) == s) return v;
    throw ValidationException("неизвестный статус предложения: " + s);
}

RescheduleOffer::RescheduleOffer(RescheduleOfferData data) : d_(std::move(data)) {
    d_.reason = util::trim(d_.reason);
    if (d_.id < 0 || d_.sessionId <= 0 || d_.clientId <= 0 || d_.itemId < 0)
        throw ValidationException("предложение должно быть связано с сессией и клиентом");
    if (d_.options.size() > kMaxOptions) throw ValidationException("в предложении не больше трёх вариантов времени");
    for (const OfferOption& o : d_.options)
        if (o.roomId <= 0) throw ValidationException("в варианте предложения не указан зал");
    if (d_.reason.empty() || util::utf8Length(d_.reason) > 300) throw ValidationException("причина предложения указана неверно");
    if (d_.status == OfferStatus::ACCEPTED) {
        if (d_.chosenIndex < 0 || d_.chosenIndex >= static_cast<int>(d_.options.size()))
            throw ValidationException("не указан выбранный вариант");
    }
    else if (d_.chosenIndex != -1) {
        throw ValidationException("выбранный вариант есть только у принятого предложения");
    }
}

void RescheduleOffer::setId(int id) {
    if (id < 0) throw ValidationException("id не может быть отрицательным");
    d_.id = id;
}

void RescheduleOffer::accept(int optionIndex) {
    using enum OfferStatus;
    if (d_.status != OPEN) throw InvalidStatusTransitionException(offerStatusLabel(d_.status), offerStatusLabel(ACCEPTED));
    if (optionIndex < 0 || optionIndex >= static_cast<int>(d_.options.size())) throw ValidationException("такого варианта времени нет");
    d_.status = ACCEPTED;
    d_.chosenIndex = optionIndex;
}

void RescheduleOffer::refund() {
    using enum OfferStatus;
    if (d_.status != OPEN) throw InvalidStatusTransitionException(offerStatusLabel(d_.status), offerStatusLabel(REFUNDED));
    d_.status = REFUNDED;
}

void RescheduleOffer::expire() {
    using enum OfferStatus;
    if (d_.status != OPEN) throw InvalidStatusTransitionException(offerStatusLabel(d_.status), offerStatusLabel(EXPIRED));
    d_.status = EXPIRED;
}

std::string RescheduleOffer::toRecord() const {
    std::string opts;
    for (const OfferOption& o : d_.options) {
        if (!opts.empty()) opts += ';';
        opts += std::format("{}@{}", std::to_string(o.roomId), o.start.toString());
    }
    return util::buildRecord(
        "OFFER|",
        d_.id,
        "|",
        d_.sessionId,
        "|",
        d_.itemId,
        "|",
        d_.clientId,
        "|",
        d_.createdAt.toString(),
        "|",
        toString(d_.status),
        "|",
        opts,
        "|",
        d_.chosenIndex,
        "|",
        util::escape(d_.reason));
}

RescheduleOffer RescheduleOffer::fromFields(const std::vector<std::string>& f) {
    if (f.size() != 9) throw ValidationException("запись «OFFER» должна содержать 9 полей");
    RescheduleOfferData d;
    d.id = util::parseInt(f[0], "id");
    d.sessionId = util::parseInt(f[1], "сессия");
    d.itemId = util::parseInt(f[2], "позиция");
    d.clientId = util::parseInt(f[3], "клиент");
    d.createdAt = DateTime::parse(f[4]);
    d.status = offerStatusFromString(f[5]);
    if (!f[6].empty()) {
        std::string cur;
        for (std::size_t i = 0; i <= f[6].size(); ++i) {
            if (i == f[6].size() || f[6][i] == ';') {
                d.options.push_back(parseOfferOption(cur));
                cur.clear();
            }
            else {
                cur += f[6][i];
            }
        }
    }
    d.chosenIndex = util::parseInt(f[7], "выбранный вариант");
    d.reason = f[8];
    return RescheduleOffer(std::move(d));
}

std::ostream& RescheduleOffer::writeTo(std::ostream& os) const {
    const auto& o = *this;
    return os << "[Предложение #" << o.getId() << " | " << offerStatusLabel(o.data().status) << "] сессия #"
              << o.data().sessionId << ", вариантов: " << o.data().options.size();
}
