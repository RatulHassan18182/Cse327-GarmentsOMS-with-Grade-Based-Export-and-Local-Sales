#ifndef SURPLUSSHOPSTRATEGY_H
#define SURPLUSSHOPSTRATEGY_H

#include "strategy/GradeStrategy.h"

using namespace std;

// Concrete strategy for grades A2, B and C
class SurplusShopStrategy : public GradeStrategy
{
public:
    SurplusShopStrategy(double pricePercent);

    string getDestination() override;
    double calculatePrice(double basePrice) override;

private:
    double pricePercent_;
};

#endif
