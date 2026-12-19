#ifndef TAKA_H
#define TAKA_H

// Adaptee interface
class Taka
{
public:
    virtual double getTaka() = 0;

    virtual ~Taka() = default;
};

#endif
