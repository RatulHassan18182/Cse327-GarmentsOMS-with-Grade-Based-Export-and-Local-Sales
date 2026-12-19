#pragma once
#include <string>

#include "orders/SampleRepository.h"

using namespace std;

struct SampleDecision {
    bool ok = false;
    string field;
    string message;
};

class SampleService {
public:
    SampleDecision decide(long long sampleId, bool approved, const string& remarks,
                          long long userId, long long buyerId);

private:
    SampleRepository samples_;
};
