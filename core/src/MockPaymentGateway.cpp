#include "MockPaymentGateway.h"
#include <format>

PaymentResult MockPaymentGateway::charge(const PaymentDetails&, double, const std::string&) {
    ++chargeCount_;
    PaymentResult r;
    r.success = true;
    r.transactionId = std::format("MOCK-{}", std::to_string(chargeCount_));
    return r;
}

void MockPaymentGateway::refund(const std::string& transactionId, double) {
    refunded_.push_back(transactionId);
}
