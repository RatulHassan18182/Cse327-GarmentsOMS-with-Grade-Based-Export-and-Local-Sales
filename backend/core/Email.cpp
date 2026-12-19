#include "core/Email.h"

#include <atomic>
#include <cstring>
#include <ctime>
#include <iostream>
#include <random>
#include <curl/curl.h>

using namespace std;

namespace {
    Config settings;

    // libcurl asks for the email text piece by piece through this function.
    struct Message {
        string text;
        size_t sent = 0;
    };

    size_t readMessage(char* buffer, size_t size, size_t count, void* userData) {
        Message* message = static_cast<Message*>(userData);
        size_t room = size * count;
        size_t left = message->text.size() - message->sent;
        size_t length = left < room ? left : room;
        memcpy(buffer, message->text.data() + message->sent, length);
        message->sent += length;
        return length;
    }

    // "Thu, 26 Nov 2026 22:10:05 +0600": the Date line every email should have.
    // (Mail providers are more likely to treat an email without it as spam.)
    string dateHeader() {
        static const char* DAYS[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
        static const char* MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                       "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
        time_t now = time(nullptr);
        tm local{};
#ifdef _WIN32
        localtime_s(&local, &now);
        long offset = 0;
        _get_timezone(&offset);
        offset = -offset;
#else
        localtime_r(&now, &local);
        long offset = local.tm_gmtoff;
#endif
        char zone[8];
        long minutes = (offset < 0 ? -offset : offset) / 60;
        snprintf(zone, sizeof zone, "%c%02ld%02ld", offset < 0 ? '-' : '+', minutes / 60, minutes % 60);
        char text[64];
        snprintf(text, sizeof text, "%s, %02d %s %d %02d:%02d:%02d %s", DAYS[local.tm_wday], local.tm_mday,
                      MONTHS[local.tm_mon], local.tm_year + 1900, local.tm_hour, local.tm_min, local.tm_sec, zone);
        return text;
    }

    // "<1795709094.42.8f3a1c@gmail.com>": a unique id for each email (also expected by mail providers).
    string messageId(const string& from) {
        static atomic<unsigned long> counter{0};
        static random_device random;
        char text[64];
        snprintf(text, sizeof text, "%lld.%lu.%08x", static_cast<long long>(time(nullptr)),
                      ++counter, static_cast<unsigned>(random()));
        auto at = from.find('@');
        return "<" + string(text) + (at == string::npos ? "@garmentsoms.local" : from.substr(at)) + ">";
    }
}

void Email::setup(const Config& config) {
    settings = config;
    curl_global_init(CURL_GLOBAL_DEFAULT);
}

bool Email::send(const string& to, const string& subject, const string& body) {
    // No email account set up yet: show the email in the terminal instead.
    if (settings.smtpUser.empty()) {
        cout << "\n----- EMAIL (not sent: no SMTP user in config.json) -----\n"
                  << "To: " << to << "\nSubject: " << subject << "\n\n" << body
                  << "\n---------------------------------------------------------\n" << endl;
        return true;
    }

    Message message;
    message.text = "Date: " + dateHeader() + "\r\n"
                   "Message-ID: " + messageId(settings.emailFrom) + "\r\n"
                   "From: GarmentsOMS <" + settings.emailFrom + ">\r\n"
                   "To: <" + to + ">\r\n"
                   "Subject: " + subject + "\r\n"
                   "MIME-Version: 1.0\r\n"
                   "Content-Type: text/plain; charset=UTF-8\r\n"
                   "\r\n" + body + "\r\n";

    CURL* curl = curl_easy_init();
    if (!curl) return false;

    struct curl_slist* recipients = curl_slist_append(nullptr, ("<" + to + ">").c_str());
    curl_easy_setopt(curl, CURLOPT_URL, settings.smtpUrl.c_str());
    curl_easy_setopt(curl, CURLOPT_USE_SSL, (long)CURLUSESSL_ALL);
    curl_easy_setopt(curl, CURLOPT_USERNAME, settings.smtpUser.c_str());
    curl_easy_setopt(curl, CURLOPT_PASSWORD, settings.smtpPassword.c_str());
    curl_easy_setopt(curl, CURLOPT_MAIL_FROM, ("<" + settings.emailFrom + ">").c_str());
    curl_easy_setopt(curl, CURLOPT_MAIL_RCPT, recipients);
    curl_easy_setopt(curl, CURLOPT_READFUNCTION, readMessage);
    curl_easy_setopt(curl, CURLOPT_READDATA, &message);
    curl_easy_setopt(curl, CURLOPT_UPLOAD, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);

    CURLcode result = curl_easy_perform(curl);
    if (result != CURLE_OK) {
        cerr << "[email] could not send to " << to << ": " << curl_easy_strerror(result) << "\n";
    } else {
        cout << "[email] sent to " << to << endl;
    }

    curl_slist_free_all(recipients);
    curl_easy_cleanup(curl);
    return result == CURLE_OK;
}
