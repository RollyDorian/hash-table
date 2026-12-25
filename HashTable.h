#pragma once

#include <cstddef>
#include <cstdint>
#include <list>
#include <string>
#include <vector>

enum class KeyType { Integer, Decimal, Text };

class Key {
public:
    Key(int number);
    bool operator==(const Key& other) const;
    bool operator!=(const Key& other) const { return !(*this == other); }
    std::string label() const;

private:
    friend class HashTable;
    friend Key parseKey(const std::string& text, KeyType type);
    Key(KeyType type, std::string text);
    std::uint64_t hashText() const;
    std::int64_t integerRemainder(std::size_t bucketCount) const;

    KeyType type_;
    int number_ = 0;
    std::string text_;
};

using Buckets = std::vector<std::list<Key>>;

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
    OperationTrace execute(Operation operation, const Key& key);

private:
    static std::size_t indexFor(const Key& key, std::size_t bucketCount);
    static std::string describeIndex(const Key& key, std::size_t bucketCount, std::size_t index);
    std::size_t traceChain(OperationTrace& trace, std::size_t bucket, const Key& key) const;
    void insertKey(OperationTrace& trace, Highlight bucket, const Key& key);
    void removeKey(OperationTrace& trace, std::size_t bucketIndex, const Key& key);

    Buckets buckets_;
    std::size_t keyCount_ = 0;
};
