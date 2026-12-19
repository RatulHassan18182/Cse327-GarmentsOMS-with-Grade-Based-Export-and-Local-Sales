#include "orders/SampleService.h"

#include "core/Database.h"
#include "notifications/NotificationService.h"

using namespace std;

namespace {
    const size_t MAX_REMARKS = 255;

    string trim(const string& text) {
        auto start = text.find_first_not_of(" \t\r\n");
        if (start == string::npos) return "";
        return text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
    }

    SampleDecision problem(const string& field, const string& message) {
        return {false, field, message};
    }
}

SampleDecision SampleService::decide(long long sampleId, bool approved, const string& remarksIn,
                                     long long userId, long long buyerId) {
    string remarks = trim(remarksIn);
    if (!approved && remarks.empty()) return problem("remarks", "Write what should be changed.");
    if (remarks.size() > MAX_REMARKS) return problem("remarks", "The comments are too long (255 characters max).");

    // Checked and saved together, so the buyer and a merchandiser can't both decide
    Database& db = Database::instance();
    db.beginTransaction();
    try {
        auto sample = samples_.findById(sampleId);
        if (!sample || (buyerId != 0 && sample->buyerId != buyerId)) {
            db.rollback();
            return problem("", "Sample not found.");
        }
        if (sample->status != "Submitted") {
            db.rollback();
            return problem("", sample->status == "Pending" ? "This sample has not been sent yet."
                                                           : "This sample was already " + sample->status + ".");
        }
        samples_.decide(sampleId, approved, remarks, userId);
        db.commit();

        if (buyerId != 0)
            NotificationService().toRole("Merchandiser", "SAMPLE", approved ? "Sample approved" : "Sample changes requested",
                sample->buyerName + (approved ? " approved the " : " asked for changes to the ") + sample->type + " of " +
                sample->poNumber + (remarks.empty() ? "." : ": \"" + remarks + "\""),
                "/merchandiser/samples.html#" + to_string(sampleId), sample->poId);
        return {true, "", sample->type + (approved ? " approved." : " rejected with comments.")};
    } catch (...) {
        db.rollback();
        throw;
    }
}
