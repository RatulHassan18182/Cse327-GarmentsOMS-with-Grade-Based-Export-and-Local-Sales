#ifndef BANGLADESHITAKA_H
#define BANGLADESHITAKA_H

#include "adapter/Taka.h"

// Concrete adaptee
class BangladeshiTaka : public Taka
{
public:
    BangladeshiTaka(double amt) : amount(amt) {}

    double getTaka() override
    {
        return amount;
    }

private:
    double amount;
};

#endif
