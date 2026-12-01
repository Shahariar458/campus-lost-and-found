#include "Matcher.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>
#include <sstream>

namespace CampusLostFound {

long long Matcher::daysFromCivil(int year, int month, int day) {
    // Howard Hinnant's civil-from-epoch algorithm (timezone-independent).
    year -= (month <= 2);
    const long long era = (year >= 0 ? year : year - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(year - era * 400);
    const unsigned doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<long long>(doe) - 719468;
}

bool Matcher::parseDateDays(const std::string& date, long long& outDays) {
    if (!Report::isValidDate(date)) {
        return false;
    }
    const std::string trimmed = Report::trim(date);
    const int year = std::stoi(trimmed.substr(0, 4));
    const int month = std::stoi(trimmed.substr(5, 2));
    const int day = std::stoi(trimmed.substr(8, 2));
    outDays = daysFromCivil(year, month, day);
    return true;
}

std::vector<std::string> Matcher::extractNormalizedTokens(const std::string& text) {
    std::string cleaned;
    cleaned.reserve(text.size());
    for (unsigned char ch : text) {
        if (std::isalnum(ch)) {
            cleaned.push_back(static_cast<char>(std::tolower(ch)));
        } else {
            cleaned.push_back(' ');
        }
    }

    std::istringstream iss(cleaned);
    std::string word;
    std::set<std::string> uniqueWords;
    std::vector<std::string> orderedUnique;
    while (iss >> word) {
        if (uniqueWords.insert(word).second) {
            orderedUnique.push_back(word);
        }
    }
    return orderedUnique;
}

MatchResult Matcher::evaluateMatch(const Report& lostReport, const Report& foundReport) {
    MatchResult result;
    result.foundReport = foundReport;
    result.score = 0;

    if (lostReport.getType() != ReportType::Lost ||
        foundReport.getType() != ReportType::Found ||
        foundReport.getStatus() != ReportStatus::Active) {
        return result;
    }

    // 1. Category match (3 points)
    const std::string lostCat = Report::toLower(Report::trim(lostReport.getCategory()));
    const std::string foundCat = Report::toLower(Report::trim(foundReport.getCategory()));
    if (!lostCat.empty() && !foundCat.empty() && lostCat == foundCat) {
        result.score += 3;
        result.reasons.push_back("Category matches (+3)");
    }

    // 2. Colour match (2 points exact, 1 point partial/substring)
    const std::string lostCol = Report::toLower(Report::trim(lostReport.getColour()));
    const std::string foundCol = Report::toLower(Report::trim(foundReport.getColour()));
    if (!lostCol.empty() && !foundCol.empty()) {
        if (lostCol == foundCol) {
            result.score += 2;
            result.reasons.push_back("Colour matches (+2)");
        } else if (lostCol.find(foundCol) != std::string::npos ||
                   foundCol.find(lostCol) != std::string::npos) {
            result.score += 1;
            result.reasons.push_back("Similar colour (+1)");
        }
    }

    // 3. Location match (2 points exact case-insensitive)
    const std::string lostLoc = Report::toLower(Report::trim(lostReport.getLocation()));
    const std::string foundLoc = Report::toLower(Report::trim(foundReport.getLocation()));
    if (!lostLoc.empty() && !foundLoc.empty() && lostLoc == foundLoc) {
        result.score += 2;
        result.reasons.push_back("Location matches (+2)");
    }

    // 4. Date proximity (within 2 days = 2 pts, 3-7 days = 1 pt)
    long long lostDays = 0;
    long long foundDays = 0;
    if (parseDateDays(lostReport.getDate(), lostDays) &&
        parseDateDays(foundReport.getDate(), foundDays)) {
        const long long diff = std::llabs(lostDays - foundDays);
        if (diff <= 2) {
            result.score += 2;
            result.reasons.push_back(diff == 0 ? "Same date (+2)" : "Date within 2 days (+2)");
        } else if (diff <= 7) {
            result.score += 1;
            result.reasons.push_back("Date within 7 days (+1)");
        }
    }

    // 5. Shared descriptive keywords from item name + keywords (1 pt each, max 3)
    const std::vector<std::string> lostTokens =
        extractNormalizedTokens(lostReport.getItemName() + " " + lostReport.getKeywords());
    const std::vector<std::string> foundTokens =
        extractNormalizedTokens(foundReport.getItemName() + " " + foundReport.getKeywords());

    std::set<std::string> foundSet(foundTokens.begin(), foundTokens.end());
    std::vector<std::string> shared;
    for (const auto& token : lostTokens) {
        if (foundSet.count(token) > 0) {
            shared.push_back(token);
            if (shared.size() == 3) {
                break;
            }
        }
    }

    if (!shared.empty()) {
        const int keywordPoints = static_cast<int>(shared.size());
        result.score += keywordPoints;
        std::string reason = "Shared keywords: ";
        for (std::size_t i = 0; i < shared.size(); ++i) {
            if (i > 0) reason += ", ";
            reason += shared[i];
        }
        reason += " (+" + std::to_string(keywordPoints) + ")";
        result.reasons.push_back(reason);
    }

    return result;
}

std::vector<MatchResult> Matcher::findRankedMatches(const Report& lostReport,
                                                    const std::vector<Report>& allReports) {
    std::vector<MatchResult> matches;
    if (lostReport.getType() != ReportType::Lost) {
        return matches;
    }

    for (const auto& candidate : allReports) {
        if (candidate.getType() != ReportType::Found ||
            candidate.getStatus() != ReportStatus::Active) {
            continue;
        }
        MatchResult evaluated = evaluateMatch(lostReport, candidate);
        if (evaluated.score > 0) {
            matches.push_back(evaluated);
        }
    }

    std::stable_sort(matches.begin(), matches.end(),
                     [](const MatchResult& a, const MatchResult& b) {
                         return a.score > b.score;
                     });
    return matches;
}

}  // namespace CampusLostFound
