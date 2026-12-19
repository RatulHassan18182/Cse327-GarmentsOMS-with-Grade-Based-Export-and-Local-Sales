#ifndef ROLEDASHBOARD_H
#define ROLEDASHBOARD_H

#include "dashboard/DashboardRepository.h"
#include "dashboard/DashboardService.h"

using namespace std;

// Abstract product
class RoleDashboard
{
public:
    virtual Dashboard build() = 0;
    virtual ~RoleDashboard() = default;
};

// Concrete products
class MerchandiserDashboard : public RoleDashboard
{
public:
    Dashboard build() override;

private:
    DashboardRepository repo_;
};

class StoreOfficerDashboard : public RoleDashboard
{
public:
    Dashboard build() override;

private:
    DashboardRepository repo_;
};

class ProductionDashboard : public RoleDashboard
{
public:
    Dashboard build() override;

private:
    DashboardRepository repo_;
};

class QcDashboard : public RoleDashboard
{
public:
    Dashboard build() override;

private:
    DashboardRepository repo_;
};

#endif
