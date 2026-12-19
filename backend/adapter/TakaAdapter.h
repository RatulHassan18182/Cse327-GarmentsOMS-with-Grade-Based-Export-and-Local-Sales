#ifndef TAKAADAPTER_H
#define TAKAADAPTER_H

#include <cmath>
#include <stdexcept>

#include "adapter/Currency.h"
#include "adapter/Taka.h"

using namespace std;

// Adapter
class TakaAdapter : public Currency
{
public:
    TakaAdapter(Taka* tk, double rate) : taka(tk), exchangeRate(rate)
    {
        if (!isfinite(rate) || rate <= 0)
        {
            throw invalid_argument("Invalid exchange rate");
        }
    }

    double getDollar() override
    {
        double amount = taka->getTaka();
        return amount / exchangeRate;
    }

private:
    Taka* taka;
    double exchangeRate;
};

#endif
