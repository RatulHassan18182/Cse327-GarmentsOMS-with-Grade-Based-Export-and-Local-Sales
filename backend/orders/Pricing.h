#pragma once
#include <string>

#include "orders/Design.h"

using namespace std;

namespace Pricing {
    const long long MIN_ORDER = 50;
    const int MIN_DELIVERY_DAYS = 14;
    const int RUSH_BEFORE_DAYS = 30;
    const double FACTORY_MARGIN_PCT = 15;

    PriceEstimate estimate(const DesignChoice& design);

    string garmentName(const string& garment);
    string fabricName(const string& fabric);

    long long sparePieces(long long ordered);

    int daysUntil(const string& date);
}
