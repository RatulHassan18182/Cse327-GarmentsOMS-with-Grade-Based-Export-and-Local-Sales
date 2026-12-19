#include "shop/ShopService.h"

#include <iostream>
#include <map>
#include <set>
#include <thread>

#include "core/Database.h"
#include "orders/Pricing.h"
#include "observer/SurplusShop.h"
#include "observer/UserEmailObserver.h"

using namespace std;

namespace {
    // keep in sync with frontend/shop/shop-common.js
    const map<string, set<string>> COLLECTIONS = {
        {"shirts",   {"shirt"}},
        {"tshirts",  {"tshirt", "polo"}},
        {"trousers", {"pant", "shorts"}},
        {"jackets",  {"jacket"}},
        {"casual",   {"hoodie", "sweatshirt"}},
    };
    const set<string> SHOP_GRADES = {"A1", "A2", "B", "C"};

    ShopResult problem(const string& field, const string& message) {
        return {false, field, message};
    }

    string key(long long styleId, const string& grade) {
        return to_string(styleId) + "-" + grade;
    }

    struct NewProduct {
        string name;
        string grade;
        double price = 0;
    };

    string productName(const ShopProduct& product) {
        map<string, string> fabrics = {
            {"cotton", "Cotton"}, {"cotton_poly", "Cotton-Poly"}, {"polyester", "Polyester"}, {"fleece", "Fleece"}};
        string name = product.colorName;
        if (fabrics.count(product.fabric)) name += " " + fabrics[product.fabric];
        name += " " + Pricing::garmentName(product.garment);
        return name;
    }

    // Observer pattern, runs in a background thread
    void emailUsersAboutNewProducts(vector<EmailUser> users, vector<NewProduct> products) {
        try {
            SurplusShop surplusShop;

            vector<UserEmailObserver> observers;
            for (size_t i = 0; i < users.size(); i++) {
                observers.push_back(UserEmailObserver(users[i].fullName, users[i].email));
            }

            // register after the vector is full so the addresses don't change
            for (size_t i = 0; i < observers.size(); i++) {
                surplusShop.registerObserver(&observers[i]);
            }

            // users who turned the shop emails off on "My account" are unregistered
            for (size_t i = 0; i < users.size(); i++) {
                if (!users[i].wantsShopEmails) {
                    surplusShop.unregisterObserver(&observers[i]);
                }
            }

            for (size_t i = 0; i < products.size(); i++) {
                surplusShop.addProduct(products[i].name, products[i].grade, products[i].price);
            }
        } catch (const exception& error) {
            cerr << "[observer] could not send the shop emails: " << error.what() << "\n";
        } catch (...) {
            cerr << "[observer] could not send the shop emails\n";
        }
    }
}

bool ShopService::isCollection(const string& collection) {
    return collection.empty() || COLLECTIONS.count(collection);
}

vector<ShopProductView> ShopService::listProducts(const string& collection) {
    map<string, vector<ShopSize>> sizes;
    for (const ShopSize& s : shop_.sizes()) sizes[key(s.styleId, s.grade)].push_back(s);

    vector<ShopProductView> list;
    for (const ShopProduct& p : shop_.products()) {
        bool placed = false;
        for (const auto& [name, garments] : COLLECTIONS) placed = placed || garments.count(p.garment);
        if (!placed) cerr << "[shop] garment '" << p.garment << "' is in no collection; add it in ShopService.cpp\n";
        if (!collection.empty() && !COLLECTIONS.at(collection).count(p.garment)) continue;
        list.push_back({p, sizes[key(p.styleId, p.grade)], {}});
    }
    return list;
}

map<string, double> ShopService::gradePercents() {
    return shop_.gradePercents();
}

optional<ShopProductView> ShopService::getProduct(long long styleId, const string& grade) {
    if (!SHOP_GRADES.count(grade)) return nullopt;
    for (ShopProductView& view : listProducts("")) {
        if (view.product.styleId == styleId && view.product.grade == grade) {
            view.defects = shop_.defects(styleId, grade);
            return view;
        }
    }
    return nullopt;
}

long long ShopService::customerIdOf(long long userId) {
    return shop_.customerIdOf(userId);
}

CartView ShopService::cart(long long customerId) {
    long long cartId = shop_.cartIdOf(customerId);
    CartView view;
    map<string, size_t> lineOf;
    for (const CartPiece& piece : shop_.cartPieces(cartId)) {
        if (piece.status != "AVAILABLE") {
            shop_.removeFromCart(cartId, piece.itemId);
            view.removed++;
            continue;
        }
        string k = to_string(piece.poItemId) + "-" + piece.grade;
        if (!lineOf.count(k)) {
            lineOf[k] = view.lines.size();
            view.lines.push_back({piece.styleId, piece.grade, piece.poItemId, piece.size, piece.garment, piece.fabric,
                                  piece.colorName, piece.colorHex, piece.price, piece.regularPrice, 0});
        }
        view.lines[lineOf[k]].quantity++;
        view.pieces++;
        view.subtotal += piece.price;
    }
    return view;
}

ShopResult ShopService::setQuantity(long long customerId, long long poItemId, const string& grade, long long quantity) {
    if (!SHOP_GRADES.count(grade)) return problem("", "That product is not in the shop.");
    if (quantity < 0) return problem("quantity", "The quantity can't be negative.");
    if (quantity > MAX_PER_LINE) return problem("quantity", "You can buy up to 10 of one size.");

    Database& db = Database::instance();
    db.beginTransaction();
    try {
        long long cartId = shop_.cartIdOf(customerId);
        vector<long long> inCart;
        for (const CartPiece& piece : shop_.cartPieces(cartId))
            if (piece.poItemId == poItemId && piece.grade == grade && piece.status == "AVAILABLE") inCart.push_back(piece.itemId);

        long long have = static_cast<long long>(inCart.size());
        string message = "Cart updated.";
        if (quantity > have) {
            auto found = shop_.pickAvailable(poItemId, grade, cartId, quantity - have);
            for (long long itemId : found) shop_.addToCart(cartId, itemId);
            long long now = have + static_cast<long long>(found.size());
            if (now == 0) {
                db.rollback();
                return problem("quantity", "Sorry, this size just sold out.");
            }
            message = now < quantity ? "Only " + to_string(now) + " of this size are left; your cart has all of them."
                                     : "Added to your cart.";
        } else {
            for (long long i = quantity; i < have; i++) shop_.removeFromCart(cartId, inCart[i]);
            message = quantity == 0 ? "Removed from your cart." : "Cart updated.";
        }
        db.commit();
        return {true, "", message};
    } catch (...) {
        db.rollback();
        throw;
    }
}

ShopResult ShopService::add(long long customerId, long long poItemId, const string& grade, long long quantity) {
    if (quantity < 1) return problem("quantity", "Choose at least 1 piece.");
    long long have = 0;
    for (const CartLine& line : cart(customerId).lines)
        if (line.poItemId == poItemId && line.grade == grade) have = line.quantity;
    if (have + quantity > MAX_PER_LINE)
        return problem("quantity", "You can buy up to 10 of one size" + string(have ? " (" + to_string(have) + " already in your cart)." : "."));
    return setQuantity(customerId, poItemId, grade, have + quantity);
}

vector<string> ShopService::gradesInShop(long long poId) {
    vector<string> grades;
    vector<ShopProduct> inShop = shop_.productsOfOrder(poId);
    for (size_t i = 0; i < inShop.size(); i++) grades.push_back(inShop[i].grade);
    return grades;
}

void ShopService::announceNewProducts(long long poId, const vector<string>& grades) {
    try {
        vector<NewProduct> products;
        vector<ShopProduct> inShop = shop_.productsOfOrder(poId);
        for (size_t i = 0; i < inShop.size(); i++) {
            bool wanted = false;
            for (size_t j = 0; j < grades.size(); j++) {
                if (inShop[i].grade == grades[j]) wanted = true;
            }
            if (!wanted) continue;

            NewProduct product;
            product.name = productName(inShop[i]);
            product.grade = inShop[i].grade;
            if (!inShop[i].gradeNote.empty()) product.grade += " (" + inShop[i].gradeNote + ")";
            product.price = inShop[i].price;
            products.push_back(product);
        }
        if (products.empty()) return;

        vector<EmailUser> users = users_.verifiedUsers();
        if (users.empty()) return;

        thread worker(emailUsersAboutNewProducts, users, products);
        worker.detach();
    } catch (const exception& error) {
        cerr << "[observer] " << error.what() << "\n";
    }
}
