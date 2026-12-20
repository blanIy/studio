#pragma once
#include <string>

// Данные карты живут только на время одной оплаты: нигде не сохраняются и не пишутся в журнал.
struct PaymentDetails {
    std::string cardNumber;
    std::string holder;
    std::string expiry;  // ММ/ГГ
    std::string cvv;

    void clear() {
        for (std::string* s : {&cardNumber, &holder, &expiry, &cvv}) {
            s->assign(s->size(), '\0');
            s->clear();
        }
    }
};

struct PaymentResult {
    bool success = false;
    std::string transactionId;
    std::string message;  // причина отказа
};

// Платёжный шлюз. Учебный проект использует заглушку, замена на реальный шлюз не меняет остальной код.
class IPaymentGateway {
public:
    virtual ~IPaymentGateway() = default;
    virtual PaymentResult charge(const PaymentDetails& card, double amount, const std::string& description) = 0;
    virtual void refund(const std::string& transactionId, double amount) = 0;
};
