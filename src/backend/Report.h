#pragma once

#include <string>

namespace CampusLostFound {

enum class ReportType {
    Lost,
    Found
};

enum class ReportStatus {
    Active,
    Resolved
};

class Report {
public:
    Report();
    Report(int id,
           const std::string& itemName,
           const std::string& category,
           const std::string& colour,
           const std::string& location,
           const std::string& date,
           const std::string& keywords,
           ReportType type,
           ReportStatus status = ReportStatus::Active,
           const std::string& photoPath = "");

    int getId() const;
    const std::string& getItemName() const;
    const std::string& getCategory() const;
    const std::string& getColour() const;
    const std::string& getLocation() const;
    const std::string& getDate() const;
    const std::string& getKeywords() const;
    ReportType getType() const;
    ReportStatus getStatus() const;
    const std::string& getPhotoPath() const;

    void setId(int id);
    void setItemName(const std::string& itemName);
    void setCategory(const std::string& category);
    void setColour(const std::string& colour);
    void setLocation(const std::string& location);
    void setDate(const std::string& date);
    void setKeywords(const std::string& keywords);
    void setType(ReportType type);
    void setStatus(ReportStatus status);
    void setPhotoPath(const std::string& photoPath);

    std::string getTypeString() const;
    std::string getStatusString() const;

    static std::string typeToString(ReportType type);
    static std::string statusToString(ReportStatus status);
    static bool tryParseType(const std::string& text, ReportType& outType);
    static bool tryParseStatus(const std::string& text, ReportStatus& outStatus);
    static bool isValidDate(const std::string& date);
    static std::string trim(const std::string& text);
    static std::string toLower(const std::string& text);

private:
    int id_;
    std::string itemName_;
    std::string category_;
    std::string colour_;
    std::string location_;
    std::string date_;
    std::string keywords_;
    ReportType type_;
    ReportStatus status_;
    std::string photoPath_;
};

}  // namespace CampusLostFound
