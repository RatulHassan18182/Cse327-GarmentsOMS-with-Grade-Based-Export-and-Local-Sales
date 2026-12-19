#ifndef OBSERVER_H
#define OBSERVER_H

#include <string>

using namespace std;

//Observer interface
//Each users
class Observer
{
public:
    virtual ~Observer() = default;

    virtual void update(string productName, string grade, double price) = 0;
};

#endif
