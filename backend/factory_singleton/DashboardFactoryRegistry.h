#ifndef DASHBOARDFACTORYREGISTRY_H
#define DASHBOARDFACTORYREGISTRY_H

#include <mutex>
#include <string>
#include <unordered_map>

#include "factory_singleton/DashboardFactory.h"

using namespace std;

// Singleton factory registry (thread safe)
class DashboardFactoryRegistry
{
public:
    static DashboardFactoryRegistry* getInstance();
    void registerFactory(const string& role, DashboardFactory* factory);
    DashboardFactory* getFactory(const string& role) const;

private:
    static int counter;
    static mutex mtx;
    DashboardFactoryRegistry();
    static DashboardFactoryRegistry* registryInstance;
    unordered_map<string, DashboardFactory*> factories;
};

#endif
