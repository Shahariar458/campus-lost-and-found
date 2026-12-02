#pragma once

#include "../backend/LostFoundSystem.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <string>


namespace CampusLostFound::UI {

enum class DetailsResult {
    Closed,
    Modified,
    Deleted,
    FindMatchesForReport,
    
    SubmitClaimForReport
};

bool ShowReportFormDialog(HWND parent,
                          LostFoundSystem& sys,
                          bool isEdit,
                          const Report* existing,
                          ReportType defaultType,
                          int* outReportId = nullptr);

DetailsResult ShowReportDetailsDialog(HWND parent,
                                      LostFoundSystem& sys,
                                      int reportId,
                                      std::string& outStatusMsg);

bool ShowClaimFormDialog(HWND parent,
                         LostFoundSystem& sys,
                         int preselectedReportId,
                         std::string& outStatusMsg);

bool ShowClaimReviewDialog(HWND parent,
                           LostFoundSystem& sys,
                           std::string& outStatusMsg);

}  // namespace CampusLostFound::UI
