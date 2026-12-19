#ifndef SUBJECT_H
#define SUBJECT_H

#include "observer/Observer.h"

using namespace std;

//Subject interface
//Shop

class Subject
{
public:
    virtual ~Subject() = default;

    virtual void registerObserver(Observer* observer) = 0;
    virtual void unregisterObserver(Observer* observer) = 0;
    virtual void notifyObservers() = 0;
};

#endif
