#ifndef BIGSIZEDECORATOR_H
#define BIGSIZEDECORATOR_H

#include <cmath>
#include <string>

#include "decorator/PriceDecorator.h"

using namespace std;

// Concrete decorator
class BigSizeDecorator : public PriceDecorator
{
public:
    string sizes_;
    double cost_;

    BigSizeDecorator(string sizes, double cost, GarmentPrice* price) : PriceDecorator(price), sizes_(sizes), cost_(cost) {}

    double getCost() const override
    {
        return PriceDecorator::getCost() + cost_;
    }

    vector<PriceLine> getLines() const override
    {
        vector<PriceLine> lines = PriceDecorator::getLines();
        lines.push_back({"Bigger sizes (" + sizes_ + ")", round(cost_ * 100.0) / 100.0});
        return lines;
    }
};

#endif
