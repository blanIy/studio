#pragma once
#include <string>
#include <vector>

#include "PaymentGateway.h"

// Заглушка шлюза: ничего не проверяет по реквизитам карты и всегда подтверждает платёж.
// Реквизиты карты не читаются и не сохраняются.
class MockPaymentGateway : public IPaymentGateway {
public:
    PaymentResult charge(const PaymentDetails& card, double amount, const std::string& description) override;
    void refund(const std::string& transactionId, double amount) override;

    int chargeCount() const { return chargeCount_; }
    const std::vector<std::string>& refundedTransactions() const { return refunded_; }

private:
    int chargeCount_ = 0;
    std::vector<std::string> refunded_;
};
