#pragma once

#include "HistoryAction.h"

#include <cstddef>

namespace CampusLostFound {

// Manually implemented LIFO linked stack used for Undo and Redo history.
class HistoryStack {
public:
    HistoryStack();
    ~HistoryStack();

    HistoryStack(const HistoryStack&) = delete;
    HistoryStack& operator=(const HistoryStack&) = delete;

    void push(const HistoryAction& action);
    bool pop(HistoryAction& outAction);
    const HistoryAction* peek() const;
    bool isEmpty() const;
    std::size_t getSize() const;
    void clear();

private:
    struct StackNode {
        HistoryAction data;
        StackNode* next;
        explicit StackNode(const HistoryAction& action) : data(action), next(nullptr) {}
    };

    StackNode* top_;
    std::size_t size_;
};

}  // namespace CampusLostFound
