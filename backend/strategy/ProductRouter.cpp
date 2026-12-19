#include "strategy/ProductRouter.h"

using namespace std;

void ProductRouter::setStrategy(GradeStrategy* s)
{
    strategy = s;
}

RouteResult ProductRouter::routeProduct(double basePrice)
{
    RouteResult result;

    if (strategy)
    {
        result.ok = true;
        result.destination = strategy->getDestination();
        result.price = strategy->calculatePrice(basePrice);
    }

    return result;
}
