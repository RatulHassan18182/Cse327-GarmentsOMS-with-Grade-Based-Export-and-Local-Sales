#pragma once
#include <optional>
#include <string>

using namespace std;

struct ResetCode {
    long long tokenId = 0;
    string codeHash;
    bool expired = false;
    int attempts = 0;
    int secondsSinceSent = 0;
};

class PasswordResetRepository {
public:
    void save(long long userId, const string& codeHash, int minutesValid);
    optional<ResetCode> findUnused(long long userId);
    void addWrongAttempt(long long tokenId);
    void markUsed(long long tokenId);
};
