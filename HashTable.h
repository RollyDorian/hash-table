#pragma once

#include <cstddef>
#include <list>
#include <string>
#include <vector>

using Buckets = std::vector<std::list<int>>;

enum class Operation { Insert, Search, Remove };
enum class OperationResult { Inserted, Duplicate, Found, NotFound, Removed };

struct Highlight {
    enum class Kind { None, Bucket, Element };

    Kind kind = Kind::None;
    std::size_t bucket = 0;
    std::size_t element = 0;
};

struct DemoStep {
    Buckets snapshot;
    Highlight highlight;
    std::string explanation;
};

struct OperationTrace {
    std::vector<DemoStep> steps;
    OperationResult result = OperationResult::NotFound;
};

class HashTable {
public:
    explicit HashTable(int bucketCount);

    // Выполняет операцию с ключом и возвращает снимки для пошагового просмотра.
    OperationTrace execute(Operation operation, int key);

private:
    std::size_t indexFor(int key) const;
    std::size_t traceChain(OperationTrace& trace, std::size_t bucket, int key) const;
    void insertKey(OperationTrace& trace, Highlight bucket, int key);
    void removeKey(OperationTrace& trace, std::size_t bucketIndex, int key);

    Buckets buckets_;
};
