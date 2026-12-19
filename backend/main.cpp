#include <chrono>
#include <iostream>
#include <thread>
#include <httplib.h>

#include "core/Config.h"
#include "core/Database.h"
#include "core/Email.h"
#include "auth/AuthController.h"
#include "buyer/BuyerController.h"
#include "merchandiser/MerchandiserController.h"
#include "grading/InspectionController.h"
#include "production/ProductionController.h"
#include "store/StoreController.h"
#include "shop/ShopController.h"
#include "notifications/NotificationController.h"
#include "admin/AdminController.h"
#include "dashboard/DashboardController.h"
#include "factory_singleton/DashboardFactory.h"
#include "factory_singleton/DashboardFactoryRegistry.h"
#include "orders/OrderDesignController.h"
#include "orders/DeadlineService.h"
#include "shop/CheckoutService.h"
#include "notifications/NotificationService.h"

using namespace std;

int main(int argc, char* argv[]) {
    const string configPath = (argc > 1) ? argv[1] : "others/config.json";

    Config config;
    try {
        config = Config::load(configPath);
        Database::instance().connect(config);
        Email::setup(config);
    } catch (const exception& error) {
        cerr << "Startup failed: " << error.what() << "\n";
        return 1;
    }

    // Factory + Singleton: one registry for the whole program, one factory per staff role.
    // Registered here, before the server starts its request threads.
    DashboardFactoryRegistry* registry = DashboardFactoryRegistry::getInstance();
    registry->registerFactory("Merchandiser", new MerchandiserDashboardFactory());
    registry->registerFactory("Store Officer", new StoreOfficerDashboardFactory());
    registry->registerFactory("Production Manager", new ProductionDashboardFactory());
    registry->registerFactory("QC Inspector", new QcDashboardFactory());

    httplib::Server server;
    server.set_payload_max_length(16 * 1024 * 1024);

    // Serve only the frontend folder (never the C++ files)
    if (!server.set_mount_point("/", config.frontendDir)) {
        cerr << "Frontend folder not found: " << config.frontendDir << "\n";
        return 1;
    }
    server.Get("/", [](const httplib::Request&, httplib::Response& response) {
        response.set_redirect("/landing/index.html");
    });
    // Pages, scripts and styles: the browser must check for a newer copy every time,
    // so a change to the site shows up on the next refresh (no old cached JavaScript)
    server.set_file_request_handler([](const httplib::Request&, httplib::Response& response) {
        response.set_header("Cache-Control", "no-cache");
    });

    // CORS headers, so the pages can call the API even when opened another way
    server.set_default_headers({
        {"Access-Control-Allow-Origin", "*"},
        {"Access-Control-Allow-Methods", "GET, POST, PUT, OPTIONS"},
        {"Access-Control-Allow-Headers", "Content-Type"},
    });
    // Browsers first send an OPTIONS "may I?" request before a JSON POST
    server.Options("/api/.*", [](const httplib::Request&, httplib::Response& response) {
        response.status = 204;
    });

    AuthController authController;
    authController.addRoutes(server);
    BuyerController buyerController;
    buyerController.addRoutes(server);
    MerchandiserController merchandiserController;
    merchandiserController.addRoutes(server);
    InspectionController inspectionController;
    inspectionController.addRoutes(server);
    ProductionController productionController;
    productionController.addRoutes(server);
    StoreController storeController;
    storeController.addRoutes(server);
    ShopController shopController;
    shopController.addRoutes(server);
    NotificationController notificationController;
    notificationController.addRoutes(server);
    AdminController adminController;
    adminController.addRoutes(server);
    DashboardController dashboardController;
    dashboardController.addRoutes(server);
    OrderDesignController orderDesignController;
    orderDesignController.addRoutes(server);
    const string siteUrl = config.siteUrl.empty() ? "http://localhost:" + to_string(config.serverPort) : config.siteUrl;
    NotificationService::setSiteUrl(siteUrl);

    // Background jobs every 10 minutes: cancel unpaid shop orders after 24 hours, report missed dates once
    thread([] {
        this_thread::sleep_for(chrono::seconds(5));
        while (true) {
            try {
                int cancelled = CheckoutService().cancelUnpaidOrders();
                int alerts = DeadlineService().sendAlerts();
                if (cancelled || alerts)
                    cout << "[jobs] " << cancelled << " unpaid shop order(s) cancelled, " << alerts << " alert(s) sent" << endl;
            } catch (const exception& error) {
                cerr << "[jobs] " << error.what() << "\n";
            }
            this_thread::sleep_for(chrono::minutes(10));
        }
    }).detach();

    cout << "GarmentsOMS is running at " << siteUrl << endl;
    if (!server.listen("127.0.0.1", config.serverPort)) {
        cerr << "Could not start the server on port " << config.serverPort << "\n";
        return 1;
    }
    return 0;
}
