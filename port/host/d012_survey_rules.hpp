#pragma once

// What the survey notice (d012_survey.cpp) reads from online/survey.json, and
// when it shows: no network here, so d012_tests checks it.
// MIT licence; see port/README.md.

#include <optional>
#include <string>
#include <string_view>

namespace d012::survey_rules {

// The file on main that names the player survey, if one is open.
inline constexpr const char *kSurveyFile =
    "https://raw.githubusercontent.com/VCKing101/Dissidia012-pc/main/online/survey.json";

// The notice shows on at most this many starts of the game for one survey.
inline constexpr int kNoticeStarts = 3;

// The survey's address starts with one of these; the game opens no other.
inline constexpr const char *kSurveySites[] = {
    "https://docs.google.com/forms/",
    "https://forms.gle/",
    "https://www.surveymonkey.com/r/",
    "https://surveymonkey.com/r/",
};

struct Survey {
    std::string url;    // as the file writes it: {version} and {platform} not yet filled
    std::string until;  // the last day it is open, "2027-01-31", or empty for no end
    std::string key;    // names the survey in settings.ini: 16 hexadecimal digits from `url`
};

// The survey in online/survey.json's text. Nothing when the file names none
// (an empty or missing "url"), and nothing with `error` set when it is not
// JSON, its "url" is not an address of kSurveySites, or its "until" is not a
// date.
[[nodiscard]] std::optional<Survey> parse_survey(std::string_view json, std::string &error);

// Whether `url` is one the game opens: https on one of kSurveySites, at most
// 2000 characters, none of them spaces, quotes or control characters, and
// braces only in {version} and {platform}.
[[nodiscard]] bool allowed_address(std::string_view url);

// `url` with {version} and {platform} replaced by the values, percent-encoded.
[[nodiscard]] std::string fill_address(std::string_view url, std::string_view version, std::string_view platform);

// Whether `text` is a date as "until" writes one: "2027-01-31".
[[nodiscard]] bool is_date(std::string_view text);

// Whether `survey` is still open on `today` ("2027-01-31").
[[nodiscard]] bool open_on(const Survey &survey, std::string_view today);

// settings.ini's survey.notices holds "key:count", the starts the notice has
// shown on for the survey `key`; another survey's count reads as 0.
[[nodiscard]] int notices_shown(std::string_view saved, std::string_view key);
[[nodiscard]] std::string notices_value(std::string_view key, int count);

// Whether the notice shows this start: an open survey, not opened or hidden
// (settings.ini's survey.closed holds its key), not yet on kNoticeStarts
// starts.
[[nodiscard]] bool notice_due(const Survey &survey, std::string_view today, std::string_view closed,
                              std::string_view notices);

} // namespace d012::survey_rules
