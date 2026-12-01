#pragma once

#include "ClaimRequest.h"

#include <cstddef>
#include <vector>

namespace CampusLostFound {

// Manually implemented FIFO linked queue for pending claim requests.
class ClaimQueue {
public:
    ClaimQueue();
    ~ClaimQueue();

    ClaimQueue(const ClaimQueue&) = delete;
    ClaimQueue& operator=(const ClaimQueue&) = delete;

    void enqueue(const ClaimRequest& request);
    bool dequeue(ClaimRequest& outRequest);
    const ClaimRequest* peek() const;
    bool isEmpty() const;
    std::size_t getSize() const;
    std::vector<ClaimRequest> getAll() const;
    void clear();

private:
    struct QueueNode {
        ClaimRequest data;
        QueueNode* next;
        explicit QueueNode(const ClaimRequest& req) : data(req), next(nullptr) {}
    };

    QueueNode* front_;
    QueueNode* rear_;
    std::size_t size_;
};

}  // namespace CampusLostFound
