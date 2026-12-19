#ifndef MARGINDECORATOR_H
#define MARGINDECORATOR_H

#include <cmath>
#include <string>

#include "decorator/PriceDecorator.h"

using namespace std;

// Concrete decorator
class MarginDecorator : public PriceDecorator
{
public:
    double percent_;

    MarginDecorator(double percent, GarmentPrice* price) : PriceDecorator(price), percent_(percent) {}

    double getCost() const override
    {
        double cost = PriceDecorator::getCost();
        double margin = cost * percent_ / 100;
        return cost + margin;
    }

    vector<PriceLine> getLines() const override
    {
        vector<PriceLine> lines = PriceDecorator::getLines();
        double margin = PriceDecorator::getCost() * percent_ / 100;
        lines.push_back({"Factory margin (" + to_string(static_cast<int>(percent_)) + "%)", round(margin * 100.0) / 100.0});
        return lines;
    }
};

#endif
