#pragma once
#include <map>
#include <string>
#include <vector>

using namespace std;

struct PrintChoice {
    string position;
    string kind;
    string text;
    string logo;
};

struct DesignChoice {
    string garment;
    string fabric;
    string colorName;
    string colorHex;
    string printMethod;
    vector<PrintChoice> prints;
    map<string, long long> sizes;
    string wantedDelivery;
    string designFile;
    string designFileName;
};

struct PriceLine {
    string label;
    double amount = 0;
};

struct PriceEstimate {
    vector<PriceLine> lines;
    long long quantity = 0;
    long long pricedFor = 0;
    double unitPrice = 0;
    double total = 0;
    double unitPriceUSD = 0;
    double totalUSD = 0;
    double exchangeRate = 0;
};
