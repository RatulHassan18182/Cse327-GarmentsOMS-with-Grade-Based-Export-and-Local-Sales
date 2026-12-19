#pragma once
#include <string>

#include "core/Config.h"

using namespace std;

namespace Email {
    void setup(const Config& config);

    bool send(const string& to, const string& subject, const string& body);
}
