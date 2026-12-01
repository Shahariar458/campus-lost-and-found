#include "HashTable.h"

namespace CampusLostFound {

HashTable::HashTable(std::size_t bucketCount)
    : buckets_(bucketCount == 0 ? 101 : bucketCount, nullptr),
      bucketCount_(bucketCount == 0 ? 101 : bucketCount),
      size_(0) {}

HashTable::~HashTable() {
    clear();
}

std::size_t HashTable::hashFunction(int id) const {
    // Handle negative IDs safely and distribute across prime bucket count.
    const long long key = (id < 0) ? -static_cast<long long>(id) : static_cast<long long>(id);
    return static_cast<std::size_t>(key) % bucketCount_;
}

std::size_t HashTable::getBucketCount() const {
    return bucketCount_;
}

std::size_t HashTable::getSize() const {
    return size_;
}

bool HashTable::insert(const Report& report) {
    const int id = report.getId();
    const std::size_t index = hashFunction(id);

    ChainNode* curr = buckets_[index];
    while (curr != nullptr) {
        if (curr->key == id) {
            return false;
        }
        curr = curr->next;
    }

    ChainNode* newNode = new ChainNode(id, report);
    newNode->next = buckets_[index];
    buckets_[index] = newNode;
    ++size_;
    return true;
}

bool HashTable::update(const Report& report) {
    Report* existing = search(report.getId());
    if (existing == nullptr) {
        return false;
    }
    *existing = report;
    return true;
}

Report* HashTable::search(int id) {
    const std::size_t index = hashFunction(id);
    ChainNode* curr = buckets_[index];
    while (curr != nullptr) {
        if (curr->key == id) {
            return &(curr->data);
        }
        curr = curr->next;
    }
    return nullptr;
}

const Report* HashTable::search(int id) const {
    const std::size_t index = hashFunction(id);
    ChainNode* curr = buckets_[index];
    while (curr != nullptr) {
        if (curr->key == id) {
            return &(curr->data);
        }
        curr = curr->next;
    }
    return nullptr;
}

bool HashTable::remove(int id) {
    const std::size_t index = hashFunction(id);
    ChainNode* prev = nullptr;
    ChainNode* curr = buckets_[index];

    while (curr != nullptr) {
        if (curr->key == id) {
            if (prev == nullptr) {
                buckets_[index] = curr->next;
            } else {
                prev->next = curr->next;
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

void HashTable::clear() {
    for (std::size_t i = 0; i < buckets_.size(); ++i) {
        ChainNode* curr = buckets_[i];
        while (curr != nullptr) {
            ChainNode* next = curr->next;
            delete curr;
            curr = next;
        }
        buckets_[i] = nullptr;
    }
    size_ = 0;
}

void HashTable::rebuild(const std::vector<Report>& reports) {
    clear();
    for (const auto& report : reports) {
        insert(report);
    }
}

}  // namespace CampusLostFound
