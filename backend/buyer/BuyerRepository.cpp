#include "buyer/BuyerRepository.h"

#include "core/Database.h"

using namespace std;

namespace {
    const string PROFILE_SQL =
        "SELECT b.buyer_id, b.name, COALESCE(b.country, ''), COALESCE(u.full_name, ''), "
        "COALESCE(b.email, ''), COALESCE(b.phone, ''), COALESCE(b.address, ''), COALESCE(u.photo, '') "
        "FROM buyers b LEFT JOIN users u ON u.user_id = b.user_id ";

    optional<BuyerProfile> firstProfile(const vector<vector<string>>& rows) {
        if (rows.empty()) return nullopt;
        BuyerProfile profile;
        profile.buyerId       = stoll(rows[0][0]);
        profile.companyName   = rows[0][1];
        profile.country       = rows[0][2];
        profile.contactPerson = rows[0][3];
        profile.email         = rows[0][4];
        profile.phone         = rows[0][5];
        profile.address       = rows[0][6];
        profile.photo         = rows[0][7];
        return profile;
    }
}

namespace {
    const string STATS_SQL =
        "SELECT b.buyer_id, b.name, COALESCE(b.country, ''), COALESCE(u.full_name, ''), "
        "COALESCE(b.email, ''), COALESCE(b.phone, ''), COALESCE(b.address, ''), "
        "COALESCE(u.username, ''), COALESCE(DATE_FORMAT(u.created_at, '%Y-%m-%d'), ''), "
        "COALESCE(DATE_FORMAT(GREATEST("
        "   COALESCE((SELECT MAX(i.created_at) FROM inquiries i WHERE i.buyer_id = b.buyer_id), '1000-01-01'), "
        "   COALESCE((SELECT MAX(po.created_at) FROM purchase_orders po WHERE po.buyer_id = b.buyer_id), '1000-01-01')"
        "), '%Y-%m-%d'), ''), "
        "(SELECT COUNT(*) FROM inquiries i WHERE i.buyer_id = b.buyer_id), "
        "(SELECT COUNT(*) FROM inquiries i WHERE i.buyer_id = b.buyer_id AND i.status IN ('Open', 'Quoted')), "
        "(SELECT COUNT(*) FROM purchase_orders po WHERE po.buyer_id = b.buyer_id), "
        "(SELECT COUNT(*) FROM purchase_orders po WHERE po.buyer_id = b.buyer_id AND po.status <> 'Closed'), "
        "(SELECT COALESCE(SUM(po.total_amount), 0) FROM purchase_orders po WHERE po.buyer_id = b.buyer_id), "
        "(SELECT COUNT(*) FROM samples sm JOIN po_styles s ON s.style_id = sm.style_id "
        "   JOIN purchase_orders po ON po.po_id = s.po_id WHERE po.buyer_id = b.buyer_id AND sm.status = 'Submitted'), "
        "COALESCE(u.photo, '') "
        "FROM buyers b LEFT JOIN users u ON u.user_id = b.user_id ";

    BuyerSummary toSummary(const vector<string>& row) {
        BuyerSummary buyer;
        buyer.profile.buyerId       = stoll(row[0]);
        buyer.profile.companyName   = row[1];
        buyer.profile.country       = row[2];
        buyer.profile.contactPerson = row[3];
        buyer.profile.email         = row[4];
        buyer.profile.phone         = row[5];
        buyer.profile.address       = row[6];
        buyer.username        = row[7];
        buyer.joinedOn        = row[8];
        buyer.lastActivity    = row[9] == "1000-01-01" ? "" : row[9];
        buyer.inquiries       = stoi(row[10]);
        buyer.openInquiries   = stoi(row[11]);
        buyer.orders          = stoi(row[12]);
        buyer.activeOrders    = stoi(row[13]);
        buyer.orderValue      = stod(row[14]);
        buyer.samplesToReview = stoi(row[15]);
        buyer.profile.photo   = row[16];
        return buyer;
    }
}

vector<BuyerSummary> BuyerRepository::listWithStats() {
    vector<BuyerSummary> list;
    for (const auto& row : Database::instance().query(STATS_SQL + "ORDER BY b.name"))
        list.push_back(toSummary(row));
    return list;
}

optional<BuyerSummary> BuyerRepository::findWithStats(long long buyerId) {
    auto rows = Database::instance().query(STATS_SQL + "WHERE b.buyer_id = ?", {to_string(buyerId)});
    if (rows.empty()) return nullopt;
    return toSummary(rows[0]);
}

optional<BuyerProfile> BuyerRepository::findByUserId(long long userId) {
    return firstProfile(Database::instance().query(PROFILE_SQL + "WHERE b.user_id = ?", {to_string(userId)}));
}

optional<BuyerProfile> BuyerRepository::findById(long long buyerId) {
    return firstProfile(Database::instance().query(PROFILE_SQL + "WHERE b.buyer_id = ?", {to_string(buyerId)}));
}

void BuyerRepository::createForUser(long long userId, const string& companyName, const string& email) {
    Database::instance().execute(
        "INSERT INTO buyers (user_id, name, email) VALUES (?, ?, ?)",
        {to_string(userId), companyName, email});
}

void BuyerRepository::update(long long userId, const BuyerProfile& profile) {
    Database::instance().execute(
        "UPDATE buyers SET name = ?, country = NULLIF(?, ''), "
        "email = NULLIF(?, ''), phone = NULLIF(?, ''), address = NULLIF(?, '') "
        "WHERE user_id = ?",
        {profile.companyName, profile.country,
         profile.email, profile.phone, profile.address, to_string(userId)});
}
