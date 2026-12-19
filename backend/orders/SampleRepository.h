#pragma once
#include <optional>
#include <string>
#include <vector>

using namespace std;

struct Sample {
    long long id = 0;
    long long poId = 0;
    long long buyerId = 0;
    string poNumber;
    string orderStatus;
    string styleName;
    string garment, colorName, colorHex;
    string buyerName;
    string type;
    string note;
    string status;
    string remarks;
    string createdAt;
    string submittedOn;
    string trackingNo;
    string approvedOn;
    string rejectedOn;
    string decidedBy;
    string decidedByRole;
};

class SampleRepository {
public:
    vector<Sample> listAll();
    optional<Sample> findById(long long sampleId);
    vector<Sample> listForOrder(long long poId);

    long long create(long long poId, const string& type, const string& note);
    void markSubmitted(long long sampleId, const string& trackingNo);
    void decide(long long sampleId, bool approved, const string& remarks, long long decidedBy);
};
