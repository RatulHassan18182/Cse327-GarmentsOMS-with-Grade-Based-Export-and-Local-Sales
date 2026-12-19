#include "dashboard/DashboardService.h"

#include <stdexcept>

#include "factory_singleton/DashboardFactory.h"
#include "factory_singleton/DashboardFactoryRegistry.h"
#include "factory_singleton/RoleDashboard.h"

using namespace std;

bool DashboardService::hasDashboard(const string& role) {
    return DashboardFactoryRegistry::getInstance()->getFactory(role) != nullptr;
}

// Factory client: the registry gives the factory for this role, the factory creates the dashboard
Dashboard DashboardService::forRole(const string& role) {
    DashboardFactoryRegistry* registry = DashboardFactoryRegistry::getInstance();
    DashboardFactory* factory = registry->getFactory(role);
    if (factory == nullptr) throw runtime_error("No dashboard for role " + role);

    RoleDashboard* dashboard = factory->createDashboard();
    try {
        Dashboard result = dashboard->build();
        delete dashboard;
        return result;
    } catch (...) {
        delete dashboard;
        throw;
    }
}
