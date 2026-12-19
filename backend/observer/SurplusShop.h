#ifndef SURPLUSSHOP_H
#define SURPLUSSHOP_H

#include <string>
#include <vector>

#include "observer/Observer.h"
#include "observer/Subject.h"

using namespace std;

// Observer pattern - concrete subject
class SurplusShop : public Subject
{
public:
    void registerObserver(Observer* observer) override;
    void unregisterObserver(Observer* observer) override;
    void notifyObservers() override;

    void addProduct(string productName, string grade, double price);

private:
    vector<Observer*> observers_;

    string productName_;
    string grade_;
    double price_ = 0.0;
};

#endif
