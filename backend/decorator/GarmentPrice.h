#ifndef GARMENTPRICE_H
#define GARMENTPRICE_H

#include <vector>

#include "orders/Design.h"

using namespace std;

// Component
class GarmentPrice
{
public:
    virtual double getCost() const = 0;
    virtual vector<PriceLine> getLines() const = 0;
    virtual ~GarmentPrice() = default;
};

#endif
