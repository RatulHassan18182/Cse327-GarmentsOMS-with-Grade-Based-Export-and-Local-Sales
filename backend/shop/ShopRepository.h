#pragma once
#include <map>
#include <string>
#include <vector>

using namespace std;

struct ShopProduct {
    long long styleId = 0;
    string grade;
    string gradeNote;
    string garment, fabric, colorName, colorHex;
    double price = 0;
    double regularPrice = 0;
    long long pieces = 0;
};

struct ShopSize {
    long long styleId = 0;
    string grade;
    long long poItemId = 0;
    string size;
    long long available = 0;
};

struct ShopDefect {
    string name;
    string severity;
    long long pieces = 0;
};

struct CartPiece {
    long long itemId = 0;
    string status;
    long long styleId = 0;
    string grade;
    long long poItemId = 0;
    string size;
    string garment, fabric, colorName, colorHex;
    double price = 0;
    double regularPrice = 0;
};

class ShopRepository {
public:
    vector<ShopProduct> products();
    vector<ShopProduct> productsOfOrder(long long poId);
    map<string, double> gradePercents();
    vector<ShopSize> sizes();
    vector<ShopDefect> defects(long long styleId, const string& grade);

    long long customerIdOf(long long userId);
    long long cartIdOf(long long customerId);
    vector<CartPiece> cartPieces(long long cartId);
    vector<long long> pickAvailable(long long poItemId, const string& grade, long long cartId, long long count);
    void addToCart(long long cartId, long long itemId);
    void removeFromCart(long long cartId, long long itemId);
};
