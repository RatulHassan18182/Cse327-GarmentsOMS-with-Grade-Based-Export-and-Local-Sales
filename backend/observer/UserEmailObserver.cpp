#include "observer/UserEmailObserver.h"
#include <cmath>
#include <iostream>
#include "core/Email.h"

using namespace std;

UserEmailObserver::UserEmailObserver(string name, string email)
{
    name_ = name;
    email_ = email;
}

void UserEmailObserver::update(string productName, string grade, double price)
{
    // round to 2 decimal places, then cut the text after 2 decimals
    double rounded = round(price * 100) / 100;
    string priceText = to_string(rounded);
    priceText = priceText.substr(0, priceText.find('.') + 3);

    string subject = "GarmentsOMS: new product in the surplus shop";

    string body = "Hello " + name_ + ",\n\n";
    body += "A new product was added to the GarmentsOMS surplus shop:\n\n";
    body += "Product: " + productName + "\n";
    body += "Grade:   " + grade + "\n";
    body += "Price:   Tk " + priceText + " per piece\n\n";
    body += "Visit the shop to see it before it sells out.\n\n";
    body += "- GarmentsOMS BD\n";
    body += "(You get this email because you have a GarmentsOMS account.)";

    
    bool sent = Email::send(email_, subject, body);
    if (!sent)
    {
        cerr << "[observer] could not email " << email_ << " about " << productName << "\n";
    }
}
