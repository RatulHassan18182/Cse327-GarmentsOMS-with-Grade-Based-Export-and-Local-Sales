#ifndef CURRENCY_H
#define CURRENCY_H

// Target interface
class Currency
{
public:
    virtual double getDollar() = 0;

    virtual ~Currency() = default;
};

#endif
