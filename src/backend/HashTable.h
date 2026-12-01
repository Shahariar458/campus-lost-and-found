#pragma once

#include "Report.h"

#include <cstddef>
#include <vector>

namespace CampusLostFound {

// Manually implemented hash table using Separate Chaining (linked chains per bucket)
// for O(1) average report lookup by unique report ID.
class HashTable {
public:
    explicit HashTable(std::size_t bucketCount = 101);
    ~HashTable();

    HashTable(const HashTable&) = delete;
    HashTable& operator=(const HashTable&) = delete;

    std::size_t hashFunction(int id) const;
    std::size_t getBucketCount() const;
    std::size_t getSize() const;

    bool insert(const Report& report);
    bool update(const Report& report);
    Report* search(int id);
    const Report* search(int id) const;
    bool remove(int id);
    void clear();
    void rebuild(const std::vector<Report>& reports);

private:
    struct ChainNode {
        int key;
        Report data;
        ChainNode* next;
        ChainNode(int k, const Report& r) : key(k), data(r), next(nullptr) {}
    };

    std::vector<ChainNode*> buckets_;
    std::size_t bucketCount_;
    std::size_t size_;
};

}  // namespace CampusLostFound
