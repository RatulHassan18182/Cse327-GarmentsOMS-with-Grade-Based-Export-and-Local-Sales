#ifndef USEREMAILOBSERVER_H
#define USEREMAILOBSERVER_H

#include <string>

#include "observer/Observer.h"

using namespace std;

//concrete observer
class UserEmailObserver : public Observer
{
public:
    UserEmailObserver(string name, string email);

    void update(string productName, string grade, double price) override;

private:
    string name_;
    string email_;
};

#endif
