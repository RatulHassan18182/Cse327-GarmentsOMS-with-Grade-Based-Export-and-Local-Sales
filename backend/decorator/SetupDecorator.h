#ifndef SETUPDECORATOR_H
#define SETUPDECORATOR_H

#include <cmath>
#include <cstdio>
#include <string>

#include "decorator/PriceDecorator.h"

using namespace std;

// Concrete decorator
class SetupDecorator : public PriceDecorator
{
public:
    double setup_;
    long long pieces_;

    SetupDecorator(double setup, long long pieces, GarmentPrice* price) : PriceDecorator(price), setup_(setup), pieces_(pieces) {}

    double getCost() const override
    {
        return PriceDecorator::getCost() + setup_ / pieces_;
    }

    vector<PriceLine> getLines() const override
    {
        vector<PriceLine> lines = PriceDecorator::getLines();
        char setupText[32];
        snprintf(setupText, sizeof setupText, "৳%.0f", setup_);
        string label = "Setup " + string(setupText) + " ÷ " + to_string(pieces_) + " pcs";
        lines.push_back({label, round(setup_ / pieces_ * 100.0) / 100.0});
        return lines;
    }
};

#endif
