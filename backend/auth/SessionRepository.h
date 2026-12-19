#pragma once
#include <optional>
#include <string>

using namespace std;

struct SessionUser {
    long long id = 0;
    string username;
    string fullName;
    string role;
};

class SessionRepository {
public:
    void create(long long userId, const string& tokenHash, int days);
    optional<SessionUser> findUser(const string& tokenHash);
    void remove(const string& tokenHash);
    void removeAllForUser(long long userId);
    void removeOthers(long long userId, const string& keepTokenHash);
};
