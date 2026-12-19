#include "strategy/ExportStrategy.h"

using namespace std;

string ExportStrategy::getDestination()
{
    return "EXPORT";
}

double ExportStrategy::calculatePrice(double basePrice)
{
    return basePrice;
}
