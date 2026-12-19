#include "strategy/SurplusShopStrategy.h"

#include <cmath>

using namespace std;

SurplusShopStrategy::SurplusShopStrategy(double pricePercent)
{
    pricePercent_ = pricePercent;
}

string SurplusShopStrategy::getDestination()
{
    return "SURPLUS";
}

double SurplusShopStrategy::calculatePrice(double basePrice)
{
    double price = basePrice * pricePercent_ / 100;

    // round to 2 decimal places
    return round(price * 100) / 100;
}
