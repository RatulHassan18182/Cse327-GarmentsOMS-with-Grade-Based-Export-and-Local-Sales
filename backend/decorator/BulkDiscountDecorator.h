#ifndef BULKDISCOUNTDECORATOR_H
#define BULKDISCOUNTDECORATOR_H

#include <cmath>
#include <string>

#include "decorator/PriceDecorator.h"

using namespace std;

// Concrete decorator
class BulkDiscountDecorator : public PriceDecorator
{
public:
    double discount_;
    long long pieces_;

    BulkDiscountDecorator(double discount, long long pieces, GarmentPrice* price)
        : PriceDecorator(price), discount_(discount), pieces_(pieces) {}

    double getCost() const override
    {
        double cost = PriceDecorator::getCost();
        double saving = cost * discount_;
        return cost - saving;
    }

    vector<PriceLine> getLines() const override
    {
        vector<PriceLine> lines = PriceDecorator::getLines();
        double saving = PriceDecorator::getCost() * discount_;
        string label = "Bulk discount (" + to_string(static_cast<int>(discount_ * 100)) + "% for " + to_string(pieces_) + " pcs)";
        lines.push_back({label, -(round(saving * 100.0) / 100.0)});
        return lines;
    }
};

#endif
