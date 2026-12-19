#ifndef PRODUCTROUTER_H
#define PRODUCTROUTER_H
#include <string>
#include "strategy/GradeStrategy.h"

using namespace std;

struct RouteResult
{
    bool ok = false;
    string destination;
    double price = 0;
};

// Context
class ProductRouter
{
public:
    void setStrategy(GradeStrategy* s);
    RouteResult routeProduct(double basePrice);

private:
    GradeStrategy* strategy = nullptr;
};

#endif
