#pragma once

#include "Report.h"

namespace CampusLostFound {

enum class HistoryActionType {
    Add,
    Update,
    Delete
};

struct HistoryAction {
    HistoryActionType type = HistoryActionType::Add;
    Report beforeReport;
    Report afterReport;

    HistoryAction() = default;
    HistoryAction(HistoryActionType actionType, const Report& before, const Report& after)
        : type(actionType), beforeReport(before), afterReport(after) {}
};

}  // namespace CampusLostFound
