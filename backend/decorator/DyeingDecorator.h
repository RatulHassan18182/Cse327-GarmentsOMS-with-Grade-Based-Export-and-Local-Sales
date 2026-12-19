#ifndef DYEINGDECORATOR_H
#define DYEINGDECORATOR_H

#include <string>

#include "decorator/PriceDecorator.h"

using namespace std;

// Concrete decorator
class DyeingDecorator : public PriceDecorator
{
public:
    string color_;
    double cost_;

    DyeingDecorator(string color, double cost, GarmentPrice* price) : PriceDecorator(price), color_(color), cost_(cost) {}

    double getCost() const override
    {
        return PriceDecorator::getCost() + cost_;
    }

    vector<PriceLine> getLines() const override
    {
        vector<PriceLine> lines = PriceDecorator::getLines();
        lines.push_back({"Dyeing (" + color_ + ")", cost_});
        return lines;
    }
};

#endif
