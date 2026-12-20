// What the survey notice reads, and when it shows (d012_survey_rules.hpp).
// MIT licence; see port/README.md.

#include "d012_survey_rules.hpp"

#include "d012_json.hpp"

#include <cstdint>
#include <cstdio>

namespace d012::survey_rules {
namespace {

constexpr std::size_t kMaxAddress = 2000;
constexpr std::string_view kVersionField = "{version}";
constexpr std::string_view kPlatformField = "{platform}";

// FNV-1a, 64 bits: a survey's name in settings.ini, the same on every system.
std::string key_of(std::string_view url) {
    std::uint64_t hash = 0xcbf29ce484222325ull;
    for (const char c : url) {
        hash ^= static_cast<unsigned char>(c);
        hash *= 0x100000001b3ull;
    }
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(hash));
    return text;
}

std::string encoded(std::string_view value) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string out;
    for (const char c : value) {
        const auto byte = static_cast<unsigned char>(c);
        if ((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') ||
            byte == '-' || byte == '_' || byte == '.' || byte == '~') {
            out += c;
        } else {
            out += '%';
            out += kHex[byte >> 4];
            out += kHex[byte & 15];
        }
    }
    return out;
}

} // namespace

bool allowed_address(std::string_view url) {
    if (url.empty() || url.size() > kMaxAddress) return false;
    bool site = false;
    for (const char *prefix : kSurveySites) {
        const std::string_view p(prefix);
        if (url.size() > p.size() && url.substr(0, p.size()) == p) site = true;
    }
    if (!site) return false;
    for (std::size_t i = 0; i < url.size(); ++i) {
        const auto c = static_cast<unsigned char>(url[i]);
        if (c <= ' ' || c >= 0x7f || c == '"' || c == '\'' || c == '<' || c == '>' || c == '\\' || c == '`')
            return false;
        if (c == '{') {
            const std::string_view rest = url.substr(i);
            if (rest.substr(0, kVersionField.size()) == kVersionField) {
                i += kVersionField.size() - 1;
            } else if (rest.substr(0, kPlatformField.size()) == kPlatformField) {
                i += kPlatformField.size() - 1;
            } else {
                return false;
            }
        } else if (c == '}') {
            return false;
        }
    }
    return true;
}

std::string fill_address(std::string_view url, std::string_view version, std::string_view platform) {
    std::string out;
    for (std::size_t i = 0; i < url.size();) {
        const std::string_view rest = url.substr(i);
        if (rest.substr(0, kVersionField.size()) == kVersionField) {
            out += encoded(version);
            i += kVersionField.size();
        } else if (rest.substr(0, kPlatformField.size()) == kPlatformField) {
            out += encoded(platform);
            i += kPlatformField.size();
        } else {
            out += url[i++];
        }
    }
    return out;
}

bool is_date(std::string_view text) {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') return false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (i == 4 || i == 7) continue;
        if (text[i] < '0' || text[i] > '9') return false;
    }
    const int month = (text[5] - '0') * 10 + (text[6] - '0');
    const int day = (text[8] - '0') * 10 + (text[9] - '0');
    return month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

std::optional<Survey> parse_survey(std::string_view text, std::string &error) {
    error.clear();
    const std::optional<json::Value> value = json::parse(text, error);
    if (!value) return std::nullopt;
    if (!value->is(json::Value::Kind::Object)) {
        error = "not a JSON object";
        return std::nullopt;
    }
    const json::Value *url = value->find("url");
    if (url == nullptr || url->is(json::Value::Kind::Null)) return std::nullopt;
    if (!url->is(json::Value::Kind::String)) {
        error = "\"url\" is not text";
        return std::nullopt;
    }
    if (url->text.empty()) return std::nullopt;
    if (!allowed_address(url->text)) {
        error = "\"url\" is not an address of a survey site the game opens";
        return std::nullopt;
    }
    Survey survey;
    survey.url = url->text;
    survey.key = key_of(survey.url);
    if (const json::Value *until = value->find("until"); until != nullptr && !until->is(json::Value::Kind::Null)) {
        if (!until->is(json::Value::Kind::String) || (!until->text.empty() && !is_date(until->text))) {
            error = "\"until\" is not a date like 2027-01-31";
            return std::nullopt;
        }
        survey.until = until->text;
    }
    return survey;
}

bool open_on(const Survey &survey, std::string_view today) {
    // Dates in this form sort as text.
    return survey.until.empty() || !is_date(today) || today <= std::string_view(survey.until);
}

int notices_shown(std::string_view saved, std::string_view key) {
    const std::size_t colon = saved.find(':');
    if (colon == std::string_view::npos || saved.substr(0, colon) != key) return 0;
    int count = 0;
    for (const char c : saved.substr(colon + 1)) {
        if (c < '0' || c > '9') return 0;
        count = count * 10 + (c - '0');
        if (count > 1000) return 1000;
    }
    return count;
}

std::string notices_value(std::string_view key, int count) {
    return std::string(key) + ":" + std::to_string(count);
}

bool notice_due(const Survey &survey, std::string_view today, std::string_view closed, std::string_view notices) {
    return open_on(survey, today) && closed != survey.key && notices_shown(notices, survey.key) < kNoticeStarts;
}

} // namespace d012::survey_rules
