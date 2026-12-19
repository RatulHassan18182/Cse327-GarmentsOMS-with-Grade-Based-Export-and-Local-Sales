#ifndef DASHBOARDFACTORY_H
#define DASHBOARDFACTORY_H

#include "factory_singleton/RoleDashboard.h"

using namespace std;

// Abstract factory
class DashboardFactory
{
public:
    virtual RoleDashboard* createDashboard() const = 0;
    virtual ~DashboardFactory() = default;
};

// Concrete factories
class MerchandiserDashboardFactory : public DashboardFactory
{
public:
    RoleDashboard* createDashboard() const override
    {
        return new MerchandiserDashboard();
    }
};

class StoreOfficerDashboardFactory : public DashboardFactory
{
public:
    RoleDashboard* createDashboard() const override
    {
        return new StoreOfficerDashboard();
    }
};

class ProductionDashboardFactory : public DashboardFactory
{
public:
    RoleDashboard* createDashboard() const override
    {
        return new ProductionDashboard();
    }
};

class QcDashboardFactory : public DashboardFactory
{
public:
    RoleDashboard* createDashboard() const override
    {
        return new QcDashboard();
    }
};

#endif
