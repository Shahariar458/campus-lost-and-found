#include "LostFoundSystem.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace CampusLostFound {

LostFoundSystem::LostFoundSystem(const std::string& dataFilePath)
    : reportIndex_(101), dataFilePath_(dataFilePath) {}

bool LostFoundSystem::validateReport(const Report& report, std::string& errorMsg) const {
    if (Report::trim(report.getItemName()).empty()) {
        errorMsg = "Item name is required.";
        return false;
    }
    if (Report::trim(report.getCategory()).empty()) {
        errorMsg = "Category is required.";
        return false;
    }
    if (!Report::isValidDate(report.getDate())) {
        errorMsg = "Date must be a valid YYYY-MM-DD date.";
        return false;
    }
    return true;
}

int LostFoundSystem::generateNextId() const {
    int maxId = 1000;
    const std::vector<Report> all = reportList_.getAllReports();
    for (const auto& r : all) {
        if (r.getId() > maxId) {
            maxId = r.getId();
        }
    }
    return maxId + 1;
}

int LostFoundSystem::peekNextReportId() const {
    return generateNextId();
}

bool LostFoundSystem::applyAddInternal(const Report& report) {
    if (!reportList_.addReport(report)) {
        return false;
    }
    if (!reportIndex_.insert(report)) {
        reportList_.removeReport(report.getId());
        return false;
    }
    return true;
}

bool LostFoundSystem::applyUpdateInternal(const Report& report) {
    if (!reportList_.updateReport(report)) {
        return false;
    }
    if (!reportIndex_.update(report)) {
        reportIndex_.rebuild(reportList_.getAllReports());
    }
    return true;
}

bool LostFoundSystem::applyDeleteInternal(int id) {
    const bool removedList = reportList_.removeReport(id);
    const bool removedHash = reportIndex_.remove(id);
    return removedList && removedHash;
}

bool LostFoundSystem::addLostReport(int id,
                                    const std::string& itemName,
                                    const std::string& category,
                                    const std::string& colour,
                                    const std::string& location,
                                    const std::string& date,
                                    const std::string& keywords,
                                    std::string& errorMsg,
                                    int* outAssignedId) {
    Report r(id, itemName, category, colour, location, date, keywords,
             ReportType::Lost, ReportStatus::Active);
    return addReport(r, errorMsg, outAssignedId);
}

bool LostFoundSystem::addFoundReport(int id,
                                     const std::string& itemName,
                                     const std::string& category,
                                     const std::string& colour,
                                     const std::string& location,
                                     const std::string& date,
                                     const std::string& keywords,
                                     std::string& errorMsg,
                                     int* outAssignedId) {
    Report r(id, itemName, category, colour, location, date, keywords,
             ReportType::Found, ReportStatus::Active);
    return addReport(r, errorMsg, outAssignedId);
}

bool LostFoundSystem::addReport(const Report& report, std::string& errorMsg, int* outAssignedId) {
    Report toAdd = report;
    if (toAdd.getId() <= 0) {
        toAdd.setId(generateNextId());
    }

    if (!validateReport(toAdd, errorMsg)) {
        return false;
    }

    if (reportIndex_.search(toAdd.getId()) != nullptr ||
        reportList_.findById(toAdd.getId()) != nullptr) {
        errorMsg = "Report ID " + std::to_string(toAdd.getId()) + " already exists.";
        return false;
    }

    if (!applyAddInternal(toAdd)) {
        errorMsg = "Failed to insert report into storage.";
        return false;
    }

    // Record history and clear redo stack on any new modification.
    undoStack_.push(HistoryAction(HistoryActionType::Add, Report(), toAdd));
    redoStack_.clear();

    if (outAssignedId != nullptr) {
        *outAssignedId = toAdd.getId();
    }
    errorMsg.clear();
    return true;
}

bool LostFoundSystem::updateReport(const Report& updatedReport, std::string& errorMsg) {
    if (updatedReport.getId() <= 0) {
        errorMsg = "Invalid report ID.";
        return false;
    }
    if (!validateReport(updatedReport, errorMsg)) {
        return false;
    }

    const Report* existing = reportIndex_.search(updatedReport.getId());
    if (existing == nullptr) {
        errorMsg = "Report ID " + std::to_string(updatedReport.getId()) + " was not found.";
        return false;
    }

    const Report beforeCopy = *existing;
    if (!applyUpdateInternal(updatedReport)) {
        errorMsg = "Failed to update report.";
        return false;
    }

    undoStack_.push(HistoryAction(HistoryActionType::Update, beforeCopy, updatedReport));
    redoStack_.clear();
    errorMsg.clear();
    return true;
}

bool LostFoundSystem::deleteReport(int id, std::string& errorMsg) {
    const Report* existing = reportIndex_.search(id);
    if (existing == nullptr) {
        errorMsg = "Report ID " + std::to_string(id) + " was not found.";
        return false;
    }

    const Report beforeCopy = *existing;
    if (!applyDeleteInternal(id)) {
        errorMsg = "Failed to delete report.";
        return false;
    }

    undoStack_.push(HistoryAction(HistoryActionType::Delete, beforeCopy, Report()));
    redoStack_.clear();
    errorMsg.clear();
    return true;
}

std::vector<Report> LostFoundSystem::getAllReports() const {
    return reportList_.getAllReports();
}

Report* LostFoundSystem::searchById(int id) {
    // Use O(1) HashTable lookup, returning pointer synchronized with storage.
    return reportList_.findById(id);
}

const Report* LostFoundSystem::searchById(int id) const {
    return reportIndex_.search(id);
}

std::vector<Report> LostFoundSystem::searchReports(const std::string& query,
                                                   int typeFilter,
                                                   int statusFilter) const {
    const std::string q = Report::toLower(Report::trim(query));
    const std::vector<Report> all = reportList_.getAllReports();
    std::vector<Report> filtered;

    for (const auto& r : all) {
        if (typeFilter == 0 && r.getType() != ReportType::Lost) continue;
        if (typeFilter == 1 && r.getType() != ReportType::Found) continue;
        if (statusFilter == 0 && r.getStatus() != ReportStatus::Active) continue;
        if (statusFilter == 1 && r.getStatus() != ReportStatus::Resolved) continue;

        if (!q.empty()) {
            const std::string idStr = std::to_string(r.getId());
            const std::string name = Report::toLower(r.getItemName());
            const std::string cat = Report::toLower(r.getCategory());
            const std::string loc = Report::toLower(r.getLocation());
            const std::string col = Report::toLower(r.getColour());
            const std::string kw = Report::toLower(r.getKeywords());

            const bool hit = (idStr.find(q) != std::string::npos) ||
                             (name.find(q) != std::string::npos) ||
                             (cat.find(q) != std::string::npos) ||
                             (loc.find(q) != std::string::npos) ||
                             (col.find(q) != std::string::npos) ||
                             (kw.find(q) != std::string::npos);
            if (!hit) continue;
        }
        filtered.push_back(r);
    }
    return filtered;
}

std::vector<MatchResult> LostFoundSystem::findMatches(int lostReportId) const {
    const Report* target = searchById(lostReportId);
    if (target == nullptr || target->getType() != ReportType::Lost) {
        return {};
    }
    return Matcher::findRankedMatches(*target, reportList_.getAllReports());
}

bool LostFoundSystem::submitClaim(int reportId,
                                  const std::string& claimantName,
                                  const std::string& claimDetails,
                                  std::string& errorMsg) {
    const Report* target = searchById(reportId);
    if (target == nullptr) {
        errorMsg = "Report ID " + std::to_string(reportId) + " does not exist.";
        return false;
    }
    if (target->getStatus() != ReportStatus::Active) {
        errorMsg = "Report #" + std::to_string(reportId) + " is already resolved.";
        return false;
    }
    const std::string name = Report::trim(claimantName);
    const std::string details = Report::trim(claimDetails);
    if (name.empty()) {
        errorMsg = "Claimant name is required.";
        return false;
    }
    if (details.empty()) {
        errorMsg = "Ownership verification details are required.";
        return false;
    }

    claimQueue_.enqueue(ClaimRequest(reportId, name, details, "Pending Review"));
    errorMsg.clear();
    return true;
}

std::vector<ClaimRequest> LostFoundSystem::getPendingClaims() const {
    return claimQueue_.getAll();
}

bool LostFoundSystem::peekNextClaim(ClaimRequest& outClaim) const {
    const ClaimRequest* front = claimQueue_.peek();
    if (front == nullptr) {
        return false;
    }
    outClaim = *front;
    return true;
}

bool LostFoundSystem::processNextClaim(ClaimRequest& outClaim, std::string& errorMsg) {
    if (!claimQueue_.dequeue(outClaim)) {
        errorMsg = "No pending claim requests in the queue.";
        return false;
    }
    errorMsg.clear();
    return true;
}

bool LostFoundSystem::approveNextClaim(std::string& outMessage) {
    ClaimRequest next;
    if (!claimQueue_.dequeue(next)) {
        outMessage = "No pending claim requests to approve.";
        return false;
    }

    const Report* existing = searchById(next.reportId);
    if (existing == nullptr) {
        outMessage = "Claim for Report #" + std::to_string(next.reportId) +
                     " dequeued, but the report no longer exists.";
        return true;
    }

    if (existing->getStatus() == ReportStatus::Active) {
        std::string err;
        if (!markReportResolved(next.reportId, err)) {
            outMessage = "Claim dequeued, but failed to resolve report: " + err;
            return false;
        }
    }

    outMessage = "Claim by " + next.claimantName + " approved. Report #" +
                 std::to_string(next.reportId) + " marked Resolved.";
    return true;
}

bool LostFoundSystem::rejectNextClaim(std::string& outMessage) {
    ClaimRequest next;
    if (!claimQueue_.dequeue(next)) {
        outMessage = "No pending claim requests to dismiss.";
        return false;
    }
    outMessage = "Claim by " + next.claimantName + " for Report #" +
                 std::to_string(next.reportId) + " dismissed. Report remains unchanged.";
    return true;
}

bool LostFoundSystem::markReportResolved(int reportId, std::string& errorMsg) {
    const Report* existing = searchById(reportId);
    if (existing == nullptr) {
        errorMsg = "Report ID " + std::to_string(reportId) + " was not found.";
        return false;
    }
    if (existing->getStatus() == ReportStatus::Resolved) {
        errorMsg = "Report is already resolved.";
        return false;
    }
    Report updated = *existing;
    updated.setStatus(ReportStatus::Resolved);
    return updateReport(updated, errorMsg);
}

bool LostFoundSystem::undo(std::string& outActionDescription) {
    HistoryAction action;
    if (!undoStack_.pop(action)) {
        outActionDescription = "Nothing to undo.";
        return false;
    }

    bool ok = false;
    switch (action.type) {
        case HistoryActionType::Add:
            ok = applyDeleteInternal(action.afterReport.getId());
            outActionDescription = "Undid add report #" + std::to_string(action.afterReport.getId());
            break;
        case HistoryActionType::Update:
            ok = applyUpdateInternal(action.beforeReport);
            outActionDescription = "Undid update report #" + std::to_string(action.beforeReport.getId());
            break;
        case HistoryActionType::Delete:
            ok = applyAddInternal(action.beforeReport);
            outActionDescription = "Undid delete report #" + std::to_string(action.beforeReport.getId());
            break;
    }

    if (ok) {
        redoStack_.push(action);
    }
    return ok;
}

bool LostFoundSystem::redo(std::string& outActionDescription) {
    HistoryAction action;
    if (!redoStack_.pop(action)) {
        outActionDescription = "Nothing to redo.";
        return false;
    }

    bool ok = false;
    switch (action.type) {
        case HistoryActionType::Add:
            ok = applyAddInternal(action.afterReport);
            outActionDescription = "Redid add report #" + std::to_string(action.afterReport.getId());
            break;
        case HistoryActionType::Update:
            ok = applyUpdateInternal(action.afterReport);
            outActionDescription = "Redid update report #" + std::to_string(action.afterReport.getId());
            break;
        case HistoryActionType::Delete:
            ok = applyDeleteInternal(action.beforeReport.getId());
            outActionDescription = "Redid delete report #" + std::to_string(action.beforeReport.getId());
            break;
    }

    if (ok) {
        undoStack_.push(action);
    }
    return ok;
}

bool LostFoundSystem::canUndo() const {
    return !undoStack_.isEmpty();
}

bool LostFoundSystem::canRedo() const {
    return !redoStack_.isEmpty();
}

DashboardStats LostFoundSystem::getDashboardStats() const {
    DashboardStats stats;
    const std::vector<Report> all = reportList_.getAllReports();
    stats.totalReports = static_cast<int>(all.size());
    for (const auto& r : all) {
        if (r.getType() == ReportType::Lost) {
            ++stats.lostReports;
            if (r.getStatus() == ReportStatus::Active) {
                ++stats.activeLostReports;
            }
        } else {
            ++stats.foundReports;
            if (r.getStatus() == ReportStatus::Active) {
                ++stats.activeFoundReports;
            }
        }
        if (r.getStatus() == ReportStatus::Resolved) {
            ++stats.resolvedReports;
        }
    }
    stats.pendingClaims = static_cast<int>(claimQueue_.getSize());
    return stats;
}

std::string LostFoundSystem::escapeCsvField(const std::string& field) {
    bool needsQuotes = false;
    for (char c : field) {
        if (c == ',' || c == '"' || c == '\n' || c == '\r') {
            needsQuotes = true;
            break;
        }
    }
    if (!needsQuotes) {
        return field;
    }
    std::string escaped = "\"";
    for (char c : field) {
        if (c == '"') {
            escaped += "\"\"";
        } else if (c == '\r' || c == '\n') {
            escaped += ' ';
        } else {
            escaped += c;
        }
    }
    escaped += "\"";
    return escaped;
}

std::vector<std::string> LostFoundSystem::parseCsvLine(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    bool inQuotes = false;

    for (std::size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (inQuotes) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    current += '"';
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                current += c;
            }
        } else {
            if (c == '"') {
                inQuotes = true;
            } else if (c == ',') {
                fields.push_back(current);
                current.clear();
            } else if (c != '\r') {
                current += c;
            }
        }
    }
    fields.push_back(current);
    return fields;
}

bool LostFoundSystem::ensureParentDirectoryExists(const std::string& filePath) {
    std::error_code ec;
    const std::filesystem::path p(filePath);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
        return !ec;
    }
    return true;
}

bool LostFoundSystem::saveData(const std::string& customPath) const {
    const std::string targetPath = customPath.empty() ? dataFilePath_ : customPath;
    ensureParentDirectoryExists(targetPath);

    std::ofstream out(targetPath, std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    out << "id,itemName,category,colour,location,date,keywords,type,status,photoPath\n";
    const std::vector<Report> reports = reportList_.getAllReports();
    for (const auto& r : reports) {
        out << r.getId() << ','
            << escapeCsvField(r.getItemName()) << ','
            << escapeCsvField(r.getCategory()) << ','
            << escapeCsvField(r.getColour()) << ','
            << escapeCsvField(r.getLocation()) << ','
            << escapeCsvField(r.getDate()) << ','
            << escapeCsvField(r.getKeywords()) << ','
            << escapeCsvField(r.getTypeString()) << ','
            << escapeCsvField(r.getStatusString()) << ','
            << escapeCsvField(r.getPhotoPath()) << '\n';
    }
    return out.good();
}

bool LostFoundSystem::loadData(const std::string& customPath) {
    const std::string targetPath = customPath.empty() ? dataFilePath_ : customPath;

    reportList_.clear();
    reportIndex_.clear();
    undoStack_.clear();
    redoStack_.clear();
    claimQueue_.clear();

    if (!std::filesystem::exists(targetPath)) {
        // Create missing data directory and empty CSV file cleanly.
        saveData(targetPath);
        return true;
    }

    std::ifstream in(targetPath);
    if (!in.is_open()) {
        return false;
    }

    std::string line;
    bool firstLine = true;
    while (std::getline(in, line)) {
        if (Report::trim(line).empty()) {
            continue;
        }
        const std::vector<std::string> cols = parseCsvLine(line);
        if (firstLine) {
            firstLine = false;
            if (!cols.empty() && Report::toLower(Report::trim(cols[0])) == "id") {
                continue;
            }
        }
        if (cols.size() < 9) {
            continue;  // Skip malformed rows gracefully.
        }

        int id = 0;
        try {
            id = std::stoi(Report::trim(cols[0]));
        } catch (...) {
            continue;
        }
        if (id <= 0) {
            continue;
        }

        ReportType type = ReportType::Lost;
        ReportStatus status = ReportStatus::Active;
        if (!Report::tryParseType(cols[7], type)) {
            continue;
        }
        if (!Report::tryParseStatus(cols[8], status)) {
            status = ReportStatus::Active;
        }

        const std::string photoPath = (cols.size() >= 10) ? cols[9] : "";
        Report loaded(id, cols[1], cols[2], cols[3], cols[4], cols[5], cols[6],
                      type, status, photoPath);
        std::string err;
        if (validateReport(loaded, err)) {
            applyAddInternal(loaded);
        }
    }

    return true;
}

void LostFoundSystem::setDataFilePath(const std::string& path) {
    dataFilePath_ = path;
}

const std::string& LostFoundSystem::getDataFilePath() const {
    return dataFilePath_;
}

bool LostFoundSystem::importPhotoFile(const std::string& sourceFilePath,
                                      std::string& outStoredPath,
                                      std::string& errorMsg) const {
    const std::string trimmed = Report::trim(sourceFilePath);
    if (trimmed.empty()) {
        outStoredPath.clear();
        errorMsg.clear();
        return true;
    }

    std::error_code ec;
    const std::filesystem::path src = std::filesystem::u8path(trimmed);
    if (!std::filesystem::exists(src, ec) || !std::filesystem::is_regular_file(src, ec)) {
        errorMsg = "Selected photo file does not exist.";
        return false;
    }

    const std::string ext = Report::toLower(src.extension().u8string());
    if (ext != ".png" && ext != ".jpg" && ext != ".jpeg" &&
        ext != ".bmp" && ext != ".gif" && ext != ".tif" && ext != ".tiff") {
        errorMsg = "Unsupported image format. Use PNG, JPG, BMP, GIF, or TIFF.";
        return false;
    }

    const std::filesystem::path dataPath = std::filesystem::u8path(dataFilePath_);
    const std::filesystem::path baseDir = dataPath.has_parent_path()
                                              ? dataPath.parent_path()
                                              : std::filesystem::path(".");
    const std::filesystem::path photosDir = baseDir / "photos";
    std::filesystem::create_directories(photosDir, ec);
    if (ec) {
        errorMsg = "Failed to create photos storage folder.";
        return false;
    }

    // If the source file is already inside photosDir, keep its relative path.
    const std::filesystem::path canonSrc = std::filesystem::weakly_canonical(src, ec);
    const std::filesystem::path canonDir = std::filesystem::weakly_canonical(photosDir, ec);
    if (!ec && canonSrc.parent_path() == canonDir) {
        outStoredPath = "photos/" + src.filename().u8string();
        errorMsg.clear();
        return true;
    }

    static std::atomic<unsigned long long> counter{0};
    const auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::system_clock::now().time_since_epoch())
                           .count();
    const unsigned long long seq = ++counter;
    const std::string destName =
        "item_" + std::to_string(nowMs) + "_" + std::to_string(seq) + ext;
    const std::filesystem::path dest = photosDir / std::filesystem::u8path(destName);

    std::filesystem::copy_file(src, dest, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        errorMsg = "Could not copy photo into local storage.";
        return false;
    }

    outStoredPath = "photos/" + destName;
    errorMsg.clear();
    return true;
}

std::string LostFoundSystem::resolvePhotoPath(const std::string& storedPath) const {
    const std::string trimmed = Report::trim(storedPath);
    if (trimmed.empty()) {
        return "";
    }
    const std::filesystem::path p = std::filesystem::u8path(trimmed);
    if (p.is_absolute()) {
        return p.u8string();
    }
    std::error_code ec;
    if (std::filesystem::exists(p, ec)) {
        return p.u8string();
    }
    const std::filesystem::path dataPath = std::filesystem::u8path(dataFilePath_);
    if (dataPath.has_parent_path()) {
        return (dataPath.parent_path() / p).u8string();
    }
    return p.u8string();
}

int LostFoundSystem::loadSampleDemoData() {
    struct SampleRow {
        const char* name;
        const char* cat;
        const char* col;
        const char* loc;
        const char* date;
        const char* kw;
        ReportType type;
        ReportStatus status;
    };

    const SampleRow samples[] = {
        {"HydroFlask Water Bottle", "Bottle", "Matte Black", "Main Library 2nd Floor", "2026-11-28", "steel insulated bottle stickers", ReportType::Lost, ReportStatus::Active},
        {"Dell Inspiron Charger", "Electronics", "Black", "Engineering Lab 304", "2026-11-29", "65w laptop power adapter barrel", ReportType::Lost, ReportStatus::Active},
        {"Student ID Card", "ID & Cards", "Blue", "Cafeteria", "2026-11-30", "campus id card lanyard", ReportType::Lost, ReportStatus::Active},
        {"Casio Scientific Calculator", "Stationery", "Grey", "Auditorium", "2026-11-25", "fx-991ex scientific calculator", ReportType::Lost, ReportStatus::Resolved},
        {"Black Insulated Steel Bottle", "Bottle", "Black", "Main Library 2nd Floor", "2026-11-29", "insulated bottle hydroflask stickers", ReportType::Found, ReportStatus::Active},
        {"Laptop Power Adapter 65W", "Electronics", "Black", "Engineering Lab 304", "2026-11-29", "dell charger power brick", ReportType::Found, ReportStatus::Active},
        {"Blue Lanyard ID Badge", "ID & Cards", "Navy Blue", "Student Center", "2026-11-30", "campus card lanyard holder", ReportType::Found, ReportStatus::Active},
        {"Casio fx-991EX Calculator", "Stationery", "Silver Grey", "Auditorium", "2026-11-25", "casio scientific calculator", ReportType::Found, ReportStatus::Resolved},
        {"Wireless Earbuds Case", "Electronics", "White", "Sports Complex", "2026-12-01", "airpods charging case white", ReportType::Found, ReportStatus::Active}
    };

    int added = 0;
    for (const auto& s : samples) {
        Report r(0, s.name, s.cat, s.col, s.loc, s.date, s.kw, s.type, s.status);
        std::string err;
        if (addReport(r, err)) {
            ++added;
        }
    }
    if (added > 0) {
        saveData();
    }
    return added;
}

std::size_t LostFoundSystem::getLinkedListSize() const {
    return reportList_.getSize();
}

std::size_t LostFoundSystem::getHashTableSize() const {
    return reportIndex_.getSize();
}

std::size_t LostFoundSystem::getHashBucketIndex(int id) const {
    return reportIndex_.hashFunction(id);
}

const Report* LostFoundSystem::searchHashTableDirect(int id) const {
    return reportIndex_.search(id);
}

}  // namespace CampusLostFound
