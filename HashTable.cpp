#include "HashTable.h"

#include <iterator>
#include <stdexcept>

HashTable::HashTable(std::size_t bucketCount) : buckets_(bucketCount)
{
    if (bucketCount == 0) {
        throw std::invalid_argument("Bucket count must be positive");
    }
}

std::size_t HashTable::indexFor(int key) const
{
    const auto count = static_cast<Buckets::difference_type>(buckets_.size());
    const auto remainder = key % count;
    return static_cast<std::size_t>(remainder < 0 ? remainder + count : remainder);
}

std::size_t HashTable::traceChain(OperationTrace& trace, std::size_t bucket, int key) const
{
    std::size_t position = 0;
    for (const int current : buckets_[bucket]) {
        trace.steps.push_back({buckets_, {Highlight::Kind::Element, bucket, position},
            u8"Сравниваем " + std::to_string(key) + u8" и " + std::to_string(current)});
        if (current == key) {
            break;
        }
        ++position;
    }
    return position;
}

void HashTable::insertKey(OperationTrace& trace, Highlight bucket, int key)
{
    Buckets updated = buckets_;
    auto& chain = updated[bucket.bucket];
    chain.push_back(key);
    const auto inserted = Highlight{Highlight::Kind::Element, bucket.bucket, chain.size() - 1};
    trace.steps.push_back({updated, inserted, u8"Добавляем ключ в конец цепочки"});
    trace.result = OperationResult::Inserted;
    buckets_.swap(updated);
}

void HashTable::removeKey(OperationTrace& trace, Highlight element)
{
    Buckets updated = buckets_;
    auto& chain = updated[element.bucket];
    const auto position = static_cast<std::list<int>::difference_type>(element.element);
    chain.erase(std::next(chain.begin(), position));
    const auto bucket = Highlight{Highlight::Kind::Bucket, element.bucket};
    trace.steps.push_back({updated, bucket, u8"Удаляем ключ из цепочки"});
    trace.result = OperationResult::Removed;
    buckets_.swap(updated);
}

OperationTrace HashTable::execute(Operation operation, int key)
{
    OperationTrace trace;
    trace.steps.push_back({buckets_, {}, u8"Исходное состояние таблицы"});

    const auto index = indexFor(key);
    const auto bucket = Highlight{Highlight::Kind::Bucket, index};
    trace.steps.push_back({buckets_, bucket, u8"Делим " + std::to_string(key) +
        u8" на " + std::to_string(buckets_.size()) +
        u8" и приводим остаток к индексу ячейки: " + std::to_string(index)});

    if (operation == Operation::Insert && !buckets_[index].empty() && buckets_[index].front() != key) {
        trace.steps.push_back({buckets_, bucket, u8"Коллизия: разные ключи попали в одну ячейку"});
    }

    const auto position = traceChain(trace, index, key);
    const auto element = Highlight{Highlight::Kind::Element, index, position};
    const bool found = position < buckets_[index].size();

    if (operation == Operation::Insert) {
        if (found) {
            trace.steps.push_back({buckets_, element, u8"Ключ уже есть в таблице"});
            trace.result = OperationResult::Duplicate;
        } else {
            insertKey(trace, bucket, key);
        }
    } else if (!found) {
        trace.steps.push_back({buckets_, bucket, u8"Ключ не найден"});
        trace.result = OperationResult::NotFound;
    } else if (operation == Operation::Remove) {
        removeKey(trace, element);
    } else {
        trace.steps.push_back({buckets_, element, u8"Ключ найден"});
        trace.result = OperationResult::Found;
    }
    return trace;
}
