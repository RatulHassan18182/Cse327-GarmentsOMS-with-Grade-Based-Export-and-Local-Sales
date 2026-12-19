#ifndef RUSHDECORATOR_H
#define RUSHDECORATOR_H

#include <cmath>
#include <string>

#include "decorator/PriceDecorator.h"

using namespace std;

// Concrete decorator
class RushDecorator : public PriceDecorator
{
public:
    double extra_;
    int days_;

    RushDecorator(double extra, int days, GarmentPrice* price) : PriceDecorator(price), extra_(extra), days_(days) {}

    double getCost() const override
    {
        double cost = PriceDecorator::getCost();
        double rush = cost * extra_;
        return cost + rush;
    }

    vector<PriceLine> getLines() const override
    {
        vector<PriceLine> lines = PriceDecorator::getLines();
        double rush = PriceDecorator::getCost() * extra_;
        string label = "Rush delivery (+" + to_string(static_cast<int>(extra_ * 100)) + "%, under " + to_string(days_) + " days)";
        lines.push_back({label, round(rush * 100.0) / 100.0});
        return lines;
    }
};

#endif
