#include "core/Config.h"

#include <fstream>
#include <stdexcept>
#include <nlohmann/json.hpp>

using namespace std;

Config Config::load(const string& path) {
    ifstream file(path);
    if (!file) {
        throw runtime_error("Cannot open " + path + ". Copy others/config.example.json to others/config.json and fill it in.");
    }

    nlohmann::json json = nlohmann::json::parse(file, nullptr, false);
    if (json.is_discarded()) {
        throw runtime_error(path + " is not valid JSON.");
    }

    Config config;
    const auto server = json.value("server", nlohmann::json::object());
    config.serverPort  = server.value("port", config.serverPort);
    config.frontendDir = server.value("frontendDir", config.frontendDir);
    config.siteUrl     = server.value("siteUrl", config.siteUrl);

    const auto db = json.value("database", nlohmann::json::object());
    config.dbHost     = db.value("host", config.dbHost);
    config.dbPort     = db.value("port", config.dbPort);
    config.dbUser     = db.value("user", config.dbUser);
    config.dbPassword = db.value("password", config.dbPassword);
    config.dbName     = db.value("name", config.dbName);

    const auto email = json.value("email", nlohmann::json::object());
    config.smtpUrl      = email.value("smtpUrl", config.smtpUrl);
    config.smtpUser     = email.value("user", config.smtpUser);
    config.smtpPassword = email.value("password", config.smtpPassword);
    config.emailFrom    = email.value("from", config.smtpUser);
    return config;
}
