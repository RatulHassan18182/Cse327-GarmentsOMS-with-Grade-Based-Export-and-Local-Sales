#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "auth/UserRepository.h"
#include "shop/ShopRepository.h"

using namespace std;

struct ShopProductView {
    ShopProduct product;
    vector<ShopSize> sizes;
    vector<ShopDefect> defects;
};

struct CartLine {
    long long styleId = 0;
    string grade;
    long long poItemId = 0;
    string size;
    string garment, fabric, colorName, colorHex;
    double price = 0;
    double regularPrice = 0;
    long long quantity = 0;
};

struct CartView {
    vector<CartLine> lines;
    long long pieces = 0;
    double subtotal = 0;
    long long removed = 0;
};

struct ShopResult {
    bool ok = false;
    string field;
    string message;
};

class ShopService {
public:
    static constexpr long long MAX_PER_LINE = 10;

    vector<ShopProductView> listProducts(const string& collection);
    map<string, double> gradePercents();
    optional<ShopProductView> getProduct(long long styleId, const string& grade);
    static bool isCollection(const string& collection);

    long long customerIdOf(long long userId);
    CartView cart(long long customerId);
    ShopResult setQuantity(long long customerId, long long poItemId, const string& grade, long long quantity);
    ShopResult add(long long customerId, long long poItemId, const string& grade, long long quantity);

    // emails every user about new shop products (observer pattern)
    void announceNewProducts(long long poId, const vector<string>& grades);
    vector<string> gradesInShop(long long poId);

private:
    ShopRepository shop_;
    UserRepository users_;
};
