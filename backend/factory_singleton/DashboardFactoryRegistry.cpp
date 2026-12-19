#include "factory_singleton/DashboardFactoryRegistry.h"

#include <iostream>

using namespace std;

int DashboardFactoryRegistry::counter = 0;
DashboardFactoryRegistry* DashboardFactoryRegistry::registryInstance = nullptr;
mutex DashboardFactoryRegistry::mtx;

DashboardFactoryRegistry::DashboardFactoryRegistry()
{
    counter++;
    cout << "New instance of DashboardFactoryRegistry created. Number of instances created: " << counter << endl;
}

DashboardFactoryRegistry* DashboardFactoryRegistry::getInstance()
{
    mtx.lock();
    if (registryInstance == nullptr)
    {
        registryInstance = new DashboardFactoryRegistry();
    }
    mtx.unlock();
    return registryInstance;
}

void DashboardFactoryRegistry::registerFactory(const string& role, DashboardFactory* factory)
{
    factories[role] = factory;
}

DashboardFactory* DashboardFactoryRegistry::getFactory(const string& role) const
{
    auto it = factories.find(role);
    if (it != factories.end())
    {
        return it->second;
    }
    return nullptr;
}
