#ifndef GRADESTRATEGY_H
#define GRADESTRATEGY_H

#include <string>

using namespace std;

// Strategy interface
class GradeStrategy
{
public:
    
    virtual string getDestination() = 0;

    virtual double calculatePrice(double basePrice) = 0;

    virtual ~GradeStrategy() = default;
};

#endif
