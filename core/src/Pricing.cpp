#include "Pricing.h"

#include <cmath>

double roundMoney(double value) {
    return std::round(value * 100.0) / 100.0;
}

double discountedPrice(double sum, double discountPercent) {
    return roundMoney(sum * (1.0 - discountPercent / 100.0));
}
