#include "LostFoundSystem.h"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace CampusLostFound;

namespace {

int testsPassed = 0;

void check(bool condition, const std::string& name) {
    if (!condition) {
        std::cerr << "[FAIL] " << name << "\n";
        std::exit(1);
    }
    ++testsPassed;
    std::cout << "[PASS] " << name << "\n";
}

}  // namespace

int main() {
    const std::string testCsv = "build_test_data/test_reports.csv";
    std::error_code ec;
    std::filesystem::remove_all("build_test_data", ec);

    {
        LostFoundSystem sys(testCsv);
        std::string err;

        // 1. Add a Lost report
        check(sys.addLostReport(101, "Black Wallet", "Wallet", "Black", "Library",
                                "2026-11-20", "leather id cash", err),
              "1. Add Lost report");

        // 2. Add a Found report
        check(sys.addFoundReport(102, "Leather Wallet", "Wallet", "Black", "Library",
                                 "2026-11-21", "black leather cash", err),
              "2. Add Found report");

        // 3. Reject duplicate report IDs
        check(!sys.addLostReport(101, "Duplicate Item", "Other", "Red", "Quad",
                                 "2026-11-20", "dup", err),
              "3. Reject duplicate report ID");

        // 4. Search an existing and a missing ID
        const Report* foundExisting = sys.searchById(101);
        const Report* foundMissing = sys.searchById(9999);
        check(foundExisting != nullptr && foundExisting->getItemName() == "Black Wallet" &&
                  foundMissing == nullptr,
              "4. Search existing and missing ID");

        // 5. Update a report and verify the Hash Table is updated
        Report updated = *foundExisting;
        updated.setLocation("Science Building");
        updated.setColour("Dark Black");
        check(sys.updateReport(updated, err), "5a. Update report succeeds");
        const Report* hashUpdated = sys.searchHashTableDirect(101);
        check(hashUpdated != nullptr &&
                  hashUpdated->getLocation() == "Science Building" &&
                  hashUpdated->getColour() == "Dark Black",
              "5b. Hash Table reflects updated report");

        // 6. Delete a report and verify both structures are updated
        check(sys.addFoundReport(103, "Temp Keychain", "Keys", "Silver", "Gym",
                                 "2026-11-20", "metal key", err),
              "6a. Add report for deletion");
        check(sys.deleteReport(103, err), "6b. Delete report succeeds");
        check(sys.searchById(103) == nullptr &&
                  sys.searchHashTableDirect(103) == nullptr &&
                  sys.getLinkedListSize() == 2 &&
                  sys.getHashTableSize() == 2,
              "6c. Both LinkedList and HashTable updated after delete");

        // 7. Hash collision: insert different IDs that map to the same bucket (bucketCount=101)
        const int colId1 = 205;         // 205 % 101 = 3
        const int colId2 = 205 + 101;   // 306 % 101 = 3
        check(sys.getHashBucketIndex(colId1) == sys.getHashBucketIndex(colId2),
              "7a. Collision IDs share same hash bucket");
        check(sys.addFoundReport(colId1, "Blue Umbrella", "Accessories", "Blue", "Gate A",
                                 "2026-11-22", "folding umbrella", err) &&
                  sys.addFoundReport(colId2, "Red Scarf", "Clothing", "Red", "Gate B",
                                     "2026-11-22", "wool scarf", err),
              "7b. Insert colliding IDs into separate chaining bucket");
        const Report* c1 = sys.searchHashTableDirect(colId1);
        const Report* c2 = sys.searchHashTableDirect(colId2);
        check(c1 != nullptr && c1->getItemName() == "Blue Umbrella" &&
                  c2 != nullptr && c2->getItemName() == "Red Scarf",
              "7c. Search both colliding IDs accurately");

        // 8, 9, 10, 11. Matching exact, partial, ignore inactive, rank descending
        check(sys.addLostReport(500, "HydroFlask Bottle", "Bottle", "Matte Black", "Main Library",
                                "2026-11-25", "steel insulated sticker", err),
              "8a. Add target Lost report");
        check(sys.addFoundReport(501, "HydroFlask Bottle", "Bottle", "Matte Black", "Main Library",
                                 "2026-11-25", "steel insulated sticker", err),
              "8b. Add exact Found report");
        check(sys.addFoundReport(502, "Water Bottle", "Bottle", "Black", "Gym",
                                 "2026-11-28", "steel", err),
              "9a. Add partial Found report");
        Report inactiveFound(503, "HydroFlask Bottle", "Bottle", "Matte Black", "Main Library",
                             "2026-11-25", "steel insulated sticker",
                             ReportType::Found, ReportStatus::Resolved);
        check(sys.addReport(inactiveFound, err), "10a. Add resolved (inactive) Found report");

        const std::vector<MatchResult> matches = sys.findMatches(500);
        check(matches.size() >= 2, "11a. Multiple matches returned");
        check(matches[0].foundReport.getId() == 501 && matches[0].score == 12,
              "8c. Exact match scores 12/12 and ranks first");
        check(matches[1].foundReport.getId() == 502 &&
                  matches[1].score > 0 && matches[1].score < 12 &&
                  !matches[1].reasons.empty(),
              "9b. Partial match has score < 12 with reasons");
        bool containsInactive = false;
        for (const auto& m : matches) {
            if (m.foundReport.getId() == 503) containsInactive = true;
        }
        check(!containsInactive, "10b. Inactive Found reports are ignored");
        check(matches[0].score >= matches[1].score, "11b. Matches sorted descending by score");

        // 12. Claim queue FIFO order
        check(sys.submitClaim(501, "Alice", "Has mountain sticker", err) &&
                  sys.submitClaim(502, "Bob", "Dented bottom", err),
              "12a. Submit two claims");
        ClaimRequest nextClaim;
        check(sys.processNextClaim(nextClaim, err) && nextClaim.claimantName == "Alice" &&
                  sys.processNextClaim(nextClaim, err) && nextClaim.claimantName == "Bob" &&
                  sys.getPendingClaims().empty(),
              "12b. Claims processed strictly in FIFO order");

        // 13. Undo and Redo add
        int addedId = 0;
        check(sys.addLostReport(600, "AirPods", "Electronics", "White", "Lab 1",
                                "2026-11-29", "apple earbuds", err, &addedId),
              "13a. Add report for undo/redo");
        std::string desc;
        check(sys.undo(desc) && sys.searchById(600) == nullptr && sys.searchHashTableDirect(600) == nullptr,
              "13b. Undo add removes from both structures");
        check(sys.redo(desc) && sys.searchById(600) != nullptr && sys.searchHashTableDirect(600) != nullptr,
              "13c. Redo add restores in both structures");

        // 14. Undo and Redo update
        Report mod600 = *sys.searchById(600);
        mod600.setLocation("Lab 2");
        check(sys.updateReport(mod600, err), "14a. Update report 600");
        check(sys.undo(desc) && sys.searchById(600)->getLocation() == "Lab 1" &&
                  sys.searchHashTableDirect(600)->getLocation() == "Lab 1",
              "14b. Undo update restores original location");
        check(sys.redo(desc) && sys.searchById(600)->getLocation() == "Lab 2" &&
                  sys.searchHashTableDirect(600)->getLocation() == "Lab 2",
              "14c. Redo update reapplies new location");

        // 15. Undo and Redo delete
        check(sys.deleteReport(600, err), "15a. Delete report 600");
        check(sys.undo(desc) && sys.searchById(600) != nullptr && sys.searchHashTableDirect(600) != nullptr,
              "15b. Undo delete restores report");
        check(sys.redo(desc) && sys.searchById(600) == nullptr && sys.searchHashTableDirect(600) == nullptr,
              "15c. Redo delete removes report again");

        // Verify CSV escaping with commas & quotes
        check(sys.addLostReport(700, "Notebook, \"CS101\"", "Stationery", "Blue", "Room \"B\", Floor 2",
                                "2026-11-29", "spiral, notes", err),
              "16a. Add report with commas and quotes");

        // 16. Save, restart/load, and verify report data
        check(sys.saveData(), "16b. Save CSV data");
        const std::size_t savedCount = sys.getLinkedListSize();

        LostFoundSystem reloaded(testCsv);
        check(reloaded.loadData(), "16c. Reload CSV data");
        const Report* reloaded700 = reloaded.searchById(700);
        check(reloaded.getLinkedListSize() == savedCount &&
                  reloaded.getHashTableSize() == savedCount &&
                  reloaded700 != nullptr &&
                  reloaded700->getItemName() == "Notebook, \"CS101\"" &&
                  reloaded700->getLocation() == "Room \"B\", Floor 2",
              "16d. Reloaded data preserves escaped fields and structure sizes");
    }

    // 17. Handle empty data and missing CSV file
    {
        const std::string missingCsv = "build_test_data/missing_dir/new_reports.csv";
        LostFoundSystem fresh(missingCsv);
        check(fresh.loadData(), "17a. Missing CSV handled gracefully without crashing");
        check(fresh.getAllReports().empty() && std::filesystem::exists(missingCsv),
              "17b. Missing CSV creates directory/file and stays empty");
    }

    // 18. Photo upload import, validation, Undo/Redo, and CSV persistence
    {
        std::filesystem::create_directories("build_test_data/src_imgs", ec);
        const std::string dummyImg = "build_test_data/src_imgs/lost_bag.png";
        const std::string badFile = "build_test_data/src_imgs/notes.txt";
        {
            std::ofstream f1(dummyImg, std::ios::binary);
            f1 << "PNGDUMMY";
            std::ofstream f2(badFile);
            f2 << "not an image";
        }

        LostFoundSystem photoSys("build_test_data/photo_test/reports.csv");
        std::string storedPhoto, err, desc;
        check(!photoSys.importPhotoFile(badFile, storedPhoto, err),
              "18a. Reject unsupported photo extension");
        check(photoSys.importPhotoFile(dummyImg, storedPhoto, err) &&
                  !storedPhoto.empty() &&
                  std::filesystem::exists(photoSys.resolvePhotoPath(storedPhoto)),
              "18b. Import copies photo into local photos directory");

        Report lostWithPhoto(801, "Lost Backpack", "Bags", "Navy", "Library",
                             "2026-12-01", "laptop backpack",
                             ReportType::Lost, ReportStatus::Active, storedPhoto);
        check(photoSys.addReport(lostWithPhoto, err), "18c. Add Lost report with photoPath");
        check(photoSys.undo(desc) && photoSys.searchById(801) == nullptr, "18d. Undo add removes report");
        check(photoSys.redo(desc) && photoSys.searchById(801) != nullptr &&
                  photoSys.searchById(801)->getPhotoPath() == storedPhoto,
              "18e. Redo preserves photoPath");

        check(photoSys.saveData(), "18f. Save CSV with photoPath");
        LostFoundSystem reloaded("build_test_data/photo_test/reports.csv");
        check(reloaded.loadData() &&
                  reloaded.searchById(801) != nullptr &&
                  reloaded.searchById(801)->getPhotoPath() == storedPhoto,
              "18g. Reloaded CSV preserves photoPath");
    }

    std::filesystem::remove_all("build_test_data", ec);
    std::cout << "\nAll " << testsPassed << " backend checks passed successfully!\n";
    return 0;
}
