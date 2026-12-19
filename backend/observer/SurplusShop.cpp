#include "observer/SurplusShop.h"

using namespace std;

void SurplusShop::addProduct(string productName, string grade, double price)
{
    productName_ = productName;
    grade_ = grade;
    price_ = price;

    notifyObservers();
}

void SurplusShop::registerObserver(Observer* observer)
{
    observers_.push_back(observer);
}

void SurplusShop::unregisterObserver(Observer* observer)
{
    for (size_t i = 0; i < observers_.size(); i++)
    {
        if (observers_[i] == observer)
        {
            observers_.erase(observers_.begin() + i);
            break;
        }
    }
}

void SurplusShop::notifyObservers()
{
    for (size_t i = 0; i < observers_.size(); i++)
    {
        observers_[i]->update(productName_, grade_, price_);
    }
}
