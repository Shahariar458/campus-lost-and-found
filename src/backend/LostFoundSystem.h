#pragma once

#include "ClaimQueue.h"
#include "HashTable.h"
#include "HistoryStack.h"
#include "LinkedList.h"
#include "Matcher.h"
#include "Report.h"

#include <cstddef>
#include <string>
#include <vector>

namespace CampusLostFound {

struct DashboardStats {
    int totalReports = 0;
    int lostReports = 0;
    int foundReports = 0;
    int activeLostReports = 0;
    int activeFoundReports = 0;
    int resolvedReports = 0;
    int pendingClaims = 0;
};

// Main service facade coordinating LinkedList, HashTable, ClaimQueue, HistoryStack,
// Matcher, and local CSV persistence. All UI layers communicate exclusively with this class.
class LostFoundSystem {
public:
    explicit LostFoundSystem(const std::string& dataFilePath = "data/reports.csv");

    // Report creation / CRUD
    bool addLostReport(int id,
                       const std::string& itemName,
                       const std::string& category,
                       const std::string& colour,
                       const std::string& location,
                       const std::string& date,
                       const std::string& keywords,
                       std::string& errorMsg,
                       int* outAssignedId = nullptr);

    bool addFoundReport(int id,
                        const std::string& itemName,
                        const std::string& category,
                        const std::string& colour,
                        const std::string& location,
                        const std::string& date,
                        const std::string& keywords,
                        std::string& errorMsg,
                        int* outAssignedId = nullptr);

    bool addReport(const Report& report, std::string& errorMsg, int* outAssignedId = nullptr);
    bool updateReport(const Report& updatedReport, std::string& errorMsg);
    bool deleteReport(int id, std::string& errorMsg);

    // Queries
    std::vector<Report> getAllReports() const;
    Report* searchById(int id);
    const Report* searchById(int id) const;
    std::vector<Report> searchReports(const std::string& query,
                                      int typeFilter = -1,    // -1: All, 0: Lost, 1: Found
                                      int statusFilter = -1) const;  // -1: All, 0: Active, 1: Resolved

    // Smart Matching
    std::vector<MatchResult> findMatches(int lostReportId) const;

    // Claim Queue (FIFO) & Manual Operator Verification
    bool submitClaim(int reportId,
                     const std::string& claimantName,
                     const std::string& claimDetails,
                     std::string& errorMsg);
    std::vector<ClaimRequest> getPendingClaims() const;
    bool peekNextClaim(ClaimRequest& outClaim) const;
    bool processNextClaim(ClaimRequest& outClaim, std::string& errorMsg);
    bool approveNextClaim(std::string& outMessage);
    bool rejectNextClaim(std::string& outMessage);
    bool markReportResolved(int reportId, std::string& errorMsg);

    // Undo / Redo
    bool undo(std::string& outActionDescription);
    bool redo(std::string& outActionDescription);
    bool canUndo() const;
    bool canRedo() const;

    // Dashboard summary
    DashboardStats getDashboardStats() const;

    // Persistence & photo attachment storage
    bool saveData(const std::string& customPath = "") const;
    bool loadData(const std::string& customPath = "");
    void setDataFilePath(const std::string& path);
    const std::string& getDataFilePath() const;
    int loadSampleDemoData();
    bool importPhotoFile(const std::string& sourceFilePath,
                         std::string& outStoredPath,
                         std::string& errorMsg) const;
    std::string resolvePhotoPath(const std::string& storedPath) const;

    // Inspection helpers for testing / diagnostics
    std::size_t getLinkedListSize() const;
    std::size_t getHashTableSize() const;
    std::size_t getHashBucketIndex(int id) const;
    const Report* searchHashTableDirect(int id) const;
    int peekNextReportId() const;

private:
    bool validateReport(const Report& report, std::string& errorMsg) const;
    int generateNextId() const;
    bool applyAddInternal(const Report& report);
    bool applyUpdateInternal(const Report& report);
    bool applyDeleteInternal(int id);

    static std::string escapeCsvField(const std::string& field);
    static std::vector<std::string> parseCsvLine(const std::string& line);
    static bool ensureParentDirectoryExists(const std::string& filePath);

    LinkedList reportList_;
    HashTable reportIndex_;
    ClaimQueue claimQueue_;
    HistoryStack undoStack_;
    HistoryStack redoStack_;
    std::string dataFilePath_;
};

}  // namespace CampusLostFound
