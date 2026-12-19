#include "orders/Pricing.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <map>
#include <vector>

#include "decorator/BigSizeDecorator.h"
#include "decorator/BlankGarment.h"
#include "decorator/BulkDiscountDecorator.h"
#include "decorator/DyeingDecorator.h"
#include "decorator/MarginDecorator.h"
#include "decorator/PrintDecorator.h"
#include "decorator/RushDecorator.h"
#include "decorator/SetupDecorator.h"

using namespace std;

namespace {
    const map<string, double> GARMENT_BASE = {
        {"tshirt", 230}, {"polo", 360}, {"shirt", 450}, {"hoodie", 680},
        {"sweatshirt", 560}, {"jacket", 950}, {"pant", 520}, {"shorts", 340}};
    const map<string, string> GARMENT_NAME = {
        {"tshirt", "T-Shirt"}, {"polo", "Polo"}, {"shirt", "Shirt"}, {"hoodie", "Hoodie"},
        {"sweatshirt", "Sweatshirt"}, {"jacket", "Jacket"}, {"pant", "Pant"}, {"shorts", "Shorts"}};

    const map<string, double> FABRIC_FACTOR = {
        {"cotton", 1.00}, {"cotton_poly", 0.95}, {"polyester", 0.88}, {"fleece", 1.15}};
    const map<string, string> FABRIC_NAME = {
        {"cotton", "100% Cotton"}, {"cotton_poly", "Cotton-Poly Blend"},
        {"polyester", "Polyester"}, {"fleece", "Fleece"}};

    const double DYE_COST = 10;

    const map<string, double> SIZE_EXTRA = {
        {"2XL", 0.08}, {"3XL", 0.12},
        {"38", 0.08}, {"40", 0.12}};

    struct PrintPrice { double small, large, setup; string name; };
    const map<string, PrintPrice> PRINT_PRICE = {
        {"screen_print",  { 8, 15, 1000, "Screen print"}},
        {"embroidery",    {18, 55,  600, "Embroidery"}},
        {"heat_transfer", {20, 45,    0, "Heat transfer"}},
    };
    const map<string, string> POSITION_NAME = {
        {"left_chest", "Left chest"}, {"front_center", "Front centre"},
        {"back_center", "Back centre"}, {"sleeve", "Sleeve"},
        {"front_thigh", "Front thigh"}, {"back_pocket", "Back pocket"}, {"side_leg", "Side of leg"}};
    bool isLargePosition(const string& position) {
        return position == "front_center" || position == "back_center" || position == "front_thigh";
    }

    double bulkDiscount(long long pieces) {
        if (pieces >= 5000) return 0.25;
        if (pieces >= 3000) return 0.22;
        if (pieces >= 1000) return 0.18;
        if (pieces >= 500)  return 0.14;
        if (pieces >= 300)  return 0.10;
        if (pieces >= 100)  return 0.05;
        return 0.0;
    }

    const double RUSH_EXTRA = 0.15;

    double paisa(double value) { return round(value * 100.0) / 100.0; }

    void deleteAll(vector<GarmentPrice*>& made) {
        for (size_t i = 0; i < made.size(); i++) {
            delete made[i];
        }
        made.clear();
    }
}

string Pricing::garmentName(const string& garment) {
    return GARMENT_NAME.count(garment) ? GARMENT_NAME.at(garment) : garment;
}

string Pricing::fabricName(const string& fabric) {
    return FABRIC_NAME.count(fabric) ? FABRIC_NAME.at(fabric) : fabric;
}

int Pricing::daysUntil(const string& date) {
    int year, month, day;
    if (date.size() != 10 || sscanf(date.c_str(), "%4d-%2d-%2d", &year, &month, &day) != 3) return -100000;

    tm wanted = {};
    wanted.tm_year = year - 1900;
    wanted.tm_mon = month - 1;
    wanted.tm_mday = day;
    wanted.tm_hour = 12;   // midday, so daylight-saving changes can't shift the day
    time_t wantedTime = mktime(&wanted);
    // mktime "fixes" impossible dates like 31 February; if it changed anything, the date was wrong
    if (wanted.tm_year != year - 1900 || wanted.tm_mon != month - 1 || wanted.tm_mday != day) return -100000;

    time_t now = time(nullptr);
    tm today = *localtime(&now);
    today.tm_hour = 12; today.tm_min = 0; today.tm_sec = 0;
    return static_cast<int>(lround(difftime(wantedTime, mktime(&today)) / 86400.0));
}

PriceEstimate Pricing::estimate(const DesignChoice& design) {
    PriceEstimate result;

    for (const auto& [size, count] : design.sizes) result.quantity += count;
    result.pricedFor = max(result.quantity, MIN_ORDER);

    double blank = GARMENT_BASE.at(design.garment) * FABRIC_FACTOR.at(design.fabric);

    // Decorator client: start with the plain garment and wrap one decorator for each extra the buyer chose
    vector<GarmentPrice*> made;
    try {
        GarmentPrice* price = new BlankGarment(GARMENT_NAME.at(design.garment) + " in " + FABRIC_NAME.at(design.fabric), blank);
        made.push_back(price);

        if (design.colorName != "White") {
            price = new DyeingDecorator(design.colorName, DYE_COST, price);
            made.push_back(price);
        }

        double setup = 0;
        if (design.printMethod != "none") {
            const PrintPrice& print = PRINT_PRICE.at(design.printMethod);
            for (const PrintChoice& choice : design.prints) {
                double cost = isLargePosition(choice.position) ? print.large : print.small;
                price = new PrintDecorator(print.name, POSITION_NAME.at(choice.position), cost, price);
                made.push_back(price);
                setup += print.setup;
            }
        }

        if (result.quantity > 0) {
            double extra = 0;
            string bigSizes;
            for (const auto& [size, count] : design.sizes) {
                if (!SIZE_EXTRA.count(size) || count == 0) continue;
                extra += count * blank * SIZE_EXTRA.at(size);
                bigSizes += (bigSizes.empty() ? "" : ", ") + size;
            }
            if (extra > 0) {
                price = new BigSizeDecorator(bigSizes, extra / result.quantity, price);
                made.push_back(price);
            }
        }

        double discount = bulkDiscount(result.pricedFor);
        if (discount > 0) {
            price = new BulkDiscountDecorator(discount, result.pricedFor, price);
            made.push_back(price);
        }

        if (!design.wantedDelivery.empty() && daysUntil(design.wantedDelivery) < RUSH_BEFORE_DAYS) {
            price = new RushDecorator(RUSH_EXTRA, RUSH_BEFORE_DAYS, price);
            made.push_back(price);
        }

        if (setup > 0) {
            price = new SetupDecorator(setup, result.pricedFor, price);
            made.push_back(price);
        }

        price = new MarginDecorator(FACTORY_MARGIN_PCT, price);
        made.push_back(price);

        result.lines = price->getLines();
        result.unitPrice = paisa(price->getCost());
        result.total = paisa(result.unitPrice * result.quantity);
    } catch (...) {
        deleteAll(made);
        throw;
    }
    deleteAll(made);
    return result;
}

namespace {
    const double SPARE_PCT = 5;
    const long long SPARE_MIN = 5;
    const long long SPARE_MAX = 10;
}

long long Pricing::sparePieces(long long ordered) {
    if (ordered <= 0) return 0;
    long long spare = static_cast<long long>(ceil(ordered * SPARE_PCT / 100 - 1e-9));
    return clamp(spare, SPARE_MIN, SPARE_MAX);
}
