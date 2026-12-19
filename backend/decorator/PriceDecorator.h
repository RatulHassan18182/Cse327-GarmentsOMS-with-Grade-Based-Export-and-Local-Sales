#ifndef PRICEDECORATOR_H
#define PRICEDECORATOR_H

#include "decorator/GarmentPrice.h"

using namespace std;

// Decorator
class PriceDecorator : public GarmentPrice
{
public:
    GarmentPrice* price_;

    PriceDecorator(GarmentPrice* price) : price_(price) {}

    double getCost() const override
    {
        return price_->getCost();
    }

    vector<PriceLine> getLines() const override
    {
        return price_->getLines();
    }
};

#endif
