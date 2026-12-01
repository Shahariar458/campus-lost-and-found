#pragma once

#include "Report.h"

#include <cstddef>
#include <vector>

namespace CampusLostFound {

// Manually implemented singly linked list serving as the primary report storage.
class LinkedList {
public:
    LinkedList();
    ~LinkedList();

    LinkedList(const LinkedList&) = delete;
    LinkedList& operator=(const LinkedList&) = delete;

    bool addReport(const Report& report);
    bool removeReport(int id);
    bool updateReport(const Report& report);

    Report* findById(int id);
    const Report* findById(int id) const;

    std::vector<Report> getAllReports() const;
    std::size_t getSize() const;
    void clear();

private:
    struct Node {
        Report data;
        Node* next;
        explicit Node(const Report& r) : data(r), next(nullptr) {}
    };

    Node* head_;
    Node* tail_;
    std::size_t size_;
};

}  // namespace CampusLostFound
