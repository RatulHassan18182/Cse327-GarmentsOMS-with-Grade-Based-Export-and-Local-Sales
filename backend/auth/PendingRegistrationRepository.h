#pragma once
#include <optional>
#include <string>

#include "auth/UserRepository.h"

using namespace std;

struct PendingRegistration {
    NewUser user;
    string roleName;
    string codeHash;
    bool expired = false;
    int attempts = 0;
    int secondsSinceSent = 0;
};

class PendingRegistrationRepository {
public:
    void save(const NewUser& user, const string& codeHash, int minutesValid);
    optional<PendingRegistration> findByEmail(const string& email);
    void changeCode(const string& email, const string& codeHash, int minutesValid);
    void addWrongAttempt(const string& email);
    void remove(const string& email);
};
