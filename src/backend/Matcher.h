#pragma once

#include "Report.h"

#include <string>
#include <vector>

namespace CampusLostFound {

struct MatchResult {
    Report foundReport;
    int score = 0;  // 0 to 12
    std::vector<std::string> reasons;
};

// Compares a Lost report against Active Found reports using weighted scoring (max 12).
class Matcher {
public:
    static MatchResult evaluateMatch(const Report& lostReport, const Report& foundReport);
    static std::vector<MatchResult> findRankedMatches(const Report& lostReport,
                                                      const std::vector<Report>& allReports);

private:
    static long long daysFromCivil(int year, int month, int day);
    static bool parseDateDays(const std::string& date, long long& outDays);
    static std::vector<std::string> extractNormalizedTokens(const std::string& text);
};

}  // namespace CampusLostFound
