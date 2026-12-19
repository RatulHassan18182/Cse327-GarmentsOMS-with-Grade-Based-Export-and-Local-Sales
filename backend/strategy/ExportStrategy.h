#ifndef EXPORTSTRATEGY_H
#define EXPORTSTRATEGY_H

#include "strategy/GradeStrategy.h"

using namespace std;

// Concrete strategy for grade A1
class ExportStrategy : public GradeStrategy
{
public:
    string getDestination() override;
    double calculatePrice(double basePrice) override;
};

#endif
