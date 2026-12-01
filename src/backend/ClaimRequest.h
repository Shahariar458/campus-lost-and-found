#pragma once

#include <string>

namespace CampusLostFound {

struct ClaimRequest {
    int reportId = 0;
    std::string claimantName;
    std::string claimDetails;
    std::string status = "Pending Review";

    ClaimRequest() = default;
    ClaimRequest(int rId, const std::string& name, const std::string& details,
                 const std::string& reqStatus = "Pending Review")
        : reportId(rId),
          claimantName(name),
          claimDetails(details),
          status(reqStatus) {}
};

}  // namespace CampusLostFound
