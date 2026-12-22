#pragma once
#include <iosfwd>
#include <string>
#include <vector>

#include "DateTime.h"

// Предложение клиенту при поломке оборудования, когда нет ни замены, ни свободного зала на то же время.
enum class OfferStatus { OPEN, ACCEPTED, REFUNDED, EXPIRED };
std::string toString(OfferStatus s);
std::string offerStatusLabel(OfferStatus s);
OfferStatus offerStatusFromString(const std::string& s);

struct OfferOption {
    int roomId = 0;
    DateTime start;
};

struct RescheduleOfferData {
    int id = 0;
    int sessionId = 0;
    int itemId = 0;      // позиция заказа (0, если сессия создана админом без заказа)
    int clientId = 0;
    DateTime createdAt;
    OfferStatus status = OfferStatus::OPEN;
    std::vector<OfferOption> options;  // до трёх ближайших свободных окон, может быть пусто
    int chosenIndex = -1;
    std::string reason;
};

class RescheduleOffer {
public:
    static constexpr std::size_t kMaxOptions = 3;

    RescheduleOffer() = default;
    explicit RescheduleOffer(RescheduleOfferData data);

    int getId() const { return d_.id; }
    const RescheduleOfferData& data() const { return d_; }
    bool isOpen() const { return d_.status == OfferStatus::OPEN; }

    void setId(int id);
    void accept(int optionIndex);  // OPEN -> ACCEPTED
    void refund();                 // OPEN -> REFUNDED
    void expire();                 // OPEN -> EXPIRED

    std::string toRecord() const;
    static RescheduleOffer fromFields(const std::vector<std::string>& f);
    bool operator==(const RescheduleOffer& o) const { return d_.id == o.d_.id; }

private:
    RescheduleOfferData d_;

private:
    std::ostream& writeTo(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const RescheduleOffer& o) { return o.writeTo(os); }
};

