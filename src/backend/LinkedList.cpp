#include "LinkedList.h"

namespace CampusLostFound {

LinkedList::LinkedList() : head_(nullptr), tail_(nullptr), size_(0) {}

LinkedList::~LinkedList() {
    clear();
}

bool LinkedList::addReport(const Report& report) {
    // Reject duplicate IDs to maintain uniqueness invariant.
    if (findById(report.getId()) != nullptr) {
        return false;
    }

    Node* newNode = new Node(report);
    if (head_ == nullptr) {
        head_ = newNode;
        tail_ = newNode;
    } else {
        tail_->next = newNode;
        tail_ = newNode;
    }
    ++size_;
    return true;
}

bool LinkedList::removeReport(int id) {
    Node* prev = nullptr;
    Node* curr = head_;

    while (curr != nullptr) {
        if (curr->data.getId() == id) {
            if (prev == nullptr) {
                head_ = curr->next;
            } else {
                prev->next = curr->next;
            }
            if (curr == tail_) {
                tail_ = prev;
            }
            delete curr;
            --size_;
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    return false;
}

bool LinkedList::updateReport(const Report& report) {
    Report* existing = findById(report.getId());
    if (existing == nullptr) {
        return false;
    }
    *existing = report;
    return true;
}

Report* LinkedList::findById(int id) {
    Node* curr = head_;
    while (curr != nullptr) {
        if (curr->data.getId() == id) {
            return &(curr->data);
        }
        curr = curr->next;
    }
    return nullptr;
}

const Report* LinkedList::findById(int id) const {
    Node* curr = head_;
    while (curr != nullptr) {
        if (curr->data.getId() == id) {
            return &(curr->data);
        }
        curr = curr->next;
    }
    return nullptr;
}

std::vector<Report> LinkedList::getAllReports() const {
    std::vector<Report> result;
    result.reserve(size_);
    Node* curr = head_;
    while (curr != nullptr) {
        result.push_back(curr->data);
        curr = curr->next;
    }
    return result;
}

std::size_t LinkedList::getSize() const {
    return size_;
}

void LinkedList::clear() {
    Node* curr = head_;
    while (curr != nullptr) {
        Node* next = curr->next;
        delete curr;
        curr = next;
    }
    head_ = nullptr;
    tail_ = nullptr;
    size_ = 0;
}

}  // namespace CampusLostFound
