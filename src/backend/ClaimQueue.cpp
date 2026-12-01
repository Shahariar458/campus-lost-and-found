#include "ClaimQueue.h"

namespace CampusLostFound {

ClaimQueue::ClaimQueue() : front_(nullptr), rear_(nullptr), size_(0) {}

ClaimQueue::~ClaimQueue() {
    clear();
}

void ClaimQueue::enqueue(const ClaimRequest& request) {
    QueueNode* newNode = new QueueNode(request);
    if (rear_ == nullptr) {
        front_ = newNode;
        rear_ = newNode;
    } else {
        rear_->next = newNode;
        rear_ = newNode;
    }
    ++size_;
}

bool ClaimQueue::dequeue(ClaimRequest& outRequest) {
    if (isEmpty()) {
        return false;
    }
    QueueNode* temp = front_;
    outRequest = temp->data;
    front_ = front_->next;
    if (front_ == nullptr) {
        rear_ = nullptr;
    }
    delete temp;
    --size_;
    return true;
}

const ClaimRequest* ClaimQueue::peek() const {
    if (isEmpty()) {
        return nullptr;
    }
    return &(front_->data);
}

bool ClaimQueue::isEmpty() const {
    return size_ == 0;
}

std::size_t ClaimQueue::getSize() const {
    return size_;
}

std::vector<ClaimRequest> ClaimQueue::getAll() const {
    std::vector<ClaimRequest> result;
    result.reserve(size_);
    QueueNode* curr = front_;
    while (curr != nullptr) {
        result.push_back(curr->data);
        curr = curr->next;
    }
    return result;
}

void ClaimQueue::clear() {
    QueueNode* curr = front_;
    while (curr != nullptr) {
        QueueNode* next = curr->next;
        delete curr;
        curr = next;
    }
    front_ = nullptr;
    rear_ = nullptr;
    size_ = 0;
}

}  // namespace CampusLostFound
