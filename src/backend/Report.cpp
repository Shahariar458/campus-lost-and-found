#include "Report.h"

#include <algorithm>
#include <cctype>

namespace CampusLostFound {

Report::Report()
    : id_(0),
      type_(ReportType::Lost),
      status_(ReportStatus::Active) {}

Report::Report(int id,
               const std::string& itemName,
               const std::string& category,
               const std::string& colour,
               const std::string& location,
               const std::string& date,
               const std::string& keywords,
               ReportType type,
               ReportStatus status,
               const std::string& photoPath)
    : id_(id),
      itemName_(trim(itemName)),
      category_(trim(category)),
      colour_(trim(colour)),
      location_(trim(location)),
      date_(trim(date)),
      keywords_(trim(keywords)),
      type_(type),
      status_(status),
      photoPath_(trim(photoPath)) {}

int Report::getId() const { return id_; }
const std::string& Report::getItemName() const { return itemName_; }
const std::string& Report::getCategory() const { return category_; }
const std::string& Report::getColour() const { return colour_; }
const std::string& Report::getLocation() const { return location_; }
const std::string& Report::getDate() const { return date_; }
const std::string& Report::getKeywords() const { return keywords_; }
ReportType Report::getType() const { return type_; }
ReportStatus Report::getStatus() const { return status_; }
const std::string& Report::getPhotoPath() const { return photoPath_; }

void Report::setId(int id) { id_ = id; }
void Report::setItemName(const std::string& itemName) { itemName_ = trim(itemName); }
void Report::setCategory(const std::string& category) { category_ = trim(category); }
void Report::setColour(const std::string& colour) { colour_ = trim(colour); }
void Report::setLocation(const std::string& location) { location_ = trim(location); }
void Report::setDate(const std::string& date) { date_ = trim(date); }
void Report::setKeywords(const std::string& keywords) { keywords_ = trim(keywords); }
void Report::setType(ReportType type) { type_ = type; }
void Report::setStatus(ReportStatus status) { status_ = status; }
void Report::setPhotoPath(const std::string& photoPath) { photoPath_ = trim(photoPath); }

std::string Report::getTypeString() const { return typeToString(type_); }
std::string Report::getStatusString() const { return statusToString(status_); }

std::string Report::typeToString(ReportType type) {
    return (type == ReportType::Lost) ? "Lost" : "Found";
}

std::string Report::statusToString(ReportStatus status) {
    return (status == ReportStatus::Active) ? "Active" : "Resolved";
}

bool Report::tryParseType(const std::string& text, ReportType& outType) {
    const std::string normalized = toLower(trim(text));
    if (normalized == "lost") {
        outType = ReportType::Lost;
        return true;
    }
    if (normalized == "found") {
        outType = ReportType::Found;
        return true;
    }
    return false;
}

bool Report::tryParseStatus(const std::string& text, ReportStatus& outStatus) {
    const std::string normalized = toLower(trim(text));
    if (normalized == "active") {
        outStatus = ReportStatus::Active;
        return true;
    }
    if (normalized == "resolved") {
        outStatus = ReportStatus::Resolved;
        return true;
    }
    return false;
}

bool Report::isValidDate(const std::string& date) {
    const std::string d = trim(date);
    if (d.size() != 10 || d[4] != '-' || d[7] != '-') {
        return false;
    }
    for (size_t i = 0; i < d.size(); ++i) {
        if (i == 4 || i == 7) continue;
        if (!std::isdigit(static_cast<unsigned char>(d[i]))) {
            return false;
        }
    }

    const int year = std::stoi(d.substr(0, 4));
    const int month = std::stoi(d.substr(5, 2));
    const int day = std::stoi(d.substr(8, 2));

    if (year < 1900 || year > 2999 || month < 1 || month > 12 || day < 1) {
        return false;
    }

    static const int daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int maxDay = daysInMonth[month - 1];
    const bool leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
    if (month == 2 && leap) {
        maxDay = 29;
    }
    return day <= maxDay;
}

std::string Report::trim(const std::string& text) {
    size_t start = 0;
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start]))) {
        ++start;
    }
    size_t end = text.size();
    while (end > start && std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return text.substr(start, end - start);
}

std::string Report::toLower(const std::string& text) {
    std::string result = text;
    std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return result;
}

}  // namespace CampusLostFound
