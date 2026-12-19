#ifndef BLANKGARMENT_H
#define BLANKGARMENT_H

#include <cmath>
#include <string>

#include "decorator/GarmentPrice.h"

using namespace std;

// Concrete component
class BlankGarment : public GarmentPrice
{
public:
    string name_;
    double cost_;

    BlankGarment(string name, double cost) : name_(name), cost_(cost) {}

    double getCost() const override
    {
        return cost_;
    }

    vector<PriceLine> getLines() const override
    {
        vector<PriceLine> lines;
        lines.push_back({name_, round(cost_ * 100.0) / 100.0});
        return lines;
    }
};

#endif
