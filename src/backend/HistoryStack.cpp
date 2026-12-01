#include "HistoryStack.h"

namespace CampusLostFound {

HistoryStack::HistoryStack() : top_(nullptr), size_(0) {}

HistoryStack::~HistoryStack() {
    clear();
}

void HistoryStack::push(const HistoryAction& action) {
    StackNode* newNode = new StackNode(action);
    newNode->next = top_;
    top_ = newNode;
    ++size_;
}

bool HistoryStack::pop(HistoryAction& outAction) {
    if (isEmpty()) {
        return false;
    }
    StackNode* temp = top_;
    outAction = temp->data;
    top_ = top_->next;
    delete temp;
    --size_;
    return true;
}

const HistoryAction* HistoryStack::peek() const {
    if (isEmpty()) {
        return nullptr;
    }
    return &(top_->data);
}

bool HistoryStack::isEmpty() const {
    return size_ == 0;
}

std::size_t HistoryStack::getSize() const {
    return size_;
}

void HistoryStack::clear() {
    StackNode* curr = top_;
    while (curr != nullptr) {
        StackNode* next = curr->next;
        delete curr;
        curr = next;
    }
    top_ = nullptr;
    size_ = 0;
}

}  // namespace CampusLostFound
