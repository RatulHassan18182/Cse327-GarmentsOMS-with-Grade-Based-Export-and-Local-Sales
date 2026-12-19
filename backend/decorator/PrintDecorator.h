#ifndef PRINTDECORATOR_H
#define PRINTDECORATOR_H

#include <string>

#include "decorator/PriceDecorator.h"

using namespace std;

// Concrete decorator
class PrintDecorator : public PriceDecorator
{
public:
    string method_;
    string position_;
    double cost_;

    PrintDecorator(string method, string position, double cost, GarmentPrice* price)
        : PriceDecorator(price), method_(method), position_(position), cost_(cost) {}

    double getCost() const override
    {
        return PriceDecorator::getCost() + cost_;
    }

    vector<PriceLine> getLines() const override
    {
        vector<PriceLine> lines = PriceDecorator::getLines();
        lines.push_back({method_ + " · " + position_, cost_});
        return lines;
    }
};

#endif
