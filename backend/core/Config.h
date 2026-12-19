#pragma once
#include <string>

using namespace std;

struct Config {
    int serverPort = 8080;
    string frontendDir = "../frontend";
    string siteUrl;

    string dbHost = "127.0.0.1";
    int dbPort = 3306;
    string dbUser;
    string dbPassword;
    string dbName = "garmentoms_bd";

    string smtpUrl = "smtps://smtp.gmail.com:465";
    string smtpUser;
    string smtpPassword;
    string emailFrom;

    static Config load(const string& path);
};
