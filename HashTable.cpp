#include "HashTable.h"

#include <algorithm>
#include <stdexcept>

HashTable::HashTable(int bucketCount)
{
    if (bucketCount <= 0) {
        throw std::invalid_argument(u8"Число корзин должно быть положительным.");
    }
    buckets_.resize(static_cast<std::size_t>(bucketCount));
}

std::size_t HashTable::indexFor(int key) const
{
    const int count = static_cast<int>(buckets_.size());
    int remainder = key % count;
    if (remainder < 0) {
        remainder += count;
    }
    return static_cast<std::size_t>(remainder);
}

std::size_t HashTable::traceChain(OperationTrace& trace, std::size_t bucketIndex, int key) const
{
    // Если совпадения нет, позиция в конце обхода равна длине цепочки.
    std::size_t position = 0;
    for (const int currentKey : buckets_[bucketIndex]) {
        const Highlight element{Highlight::Kind::Element, bucketIndex, position};
        const std::string explanation = u8"Сравниваем " + std::to_string(key)
            + u8" и " + std::to_string(currentKey);
        trace.steps.push_back({buckets_, element, explanation});
        if (currentKey == key) {
            break;
        }
        ++position;
    }
    return position;
}

void HashTable::insertKey(OperationTrace& trace, Highlight bucket, int key)
{
    // Подготавливаем финальный снимок до применения изменения к таблице.
    Buckets updated = buckets_;
    std::list<int>& chain = updated[bucket.bucket];
    chain.push_back(key);
    const Highlight inserted{Highlight::Kind::Element, bucket.bucket, chain.size() - 1};
    trace.steps.push_back({updated, inserted, u8"Добавляем ключ в конец цепочки."});
    buckets_.swap(updated);
    trace.result = OperationResult::Inserted;
}

void HashTable::removeKey(OperationTrace& trace, std::size_t bucketIndex, int key)
{
    Buckets updated = buckets_;
    std::list<int>& chain = updated[bucketIndex];
    const auto element = std::find(chain.begin(), chain.end(), key);
    chain.erase(element);
    const Highlight bucket{Highlight::Kind::Bucket, bucketIndex};
    trace.steps.push_back({updated, bucket, u8"Удаляем ключ из цепочки."});
    buckets_.swap(updated);
    trace.result = OperationResult::Removed;
}

OperationTrace HashTable::execute(Operation operation, int key)
{
    OperationTrace trace;
    trace.steps.push_back({buckets_, {}, u8"Исходное состояние таблицы."});

    const int bucketCount = static_cast<int>(buckets_.size());
    const int remainder = key % bucketCount;
    const std::size_t bucketIndex = indexFor(key);
    const Highlight bucket{Highlight::Kind::Bucket, bucketIndex};
    std::string calculation = std::to_string(key) + " % " + std::to_string(bucketCount)
        + " = " + std::to_string(remainder);
    if (remainder < 0) {
        calculation += u8". Прибавляем " + std::to_string(bucketCount);
    }
    calculation += u8". Индекс корзины: " + std::to_string(bucketIndex) + '.';
    trace.steps.push_back({buckets_, bucket, calculation});

    const std::list<int>& chain = buckets_[bucketIndex];
    if (operation == Operation::Insert && !chain.empty() && chain.front() != key) {
        trace.steps.push_back({buckets_, bucket, u8"Коллизия: разные ключи попали в одну корзину."});
    }

    const std::size_t position = traceChain(trace, bucketIndex, key);
    const bool found = position < chain.size();
    const Highlight element{Highlight::Kind::Element, bucketIndex, position};
    if (operation == Operation::Insert && !found) {
        insertKey(trace, bucket, key);
    } else if (!found) {
        trace.steps.push_back({buckets_, bucket, u8"Ключ не найден."});
        trace.result = OperationResult::NotFound;
    } else if (operation == Operation::Remove) {
        removeKey(trace, bucketIndex, key);
    } else if (operation == Operation::Insert) {
        trace.steps.push_back({buckets_, element, u8"Ключ уже есть в таблице."});
        trace.result = OperationResult::Duplicate;
    } else {
        trace.steps.push_back({buckets_, element, u8"Ключ найден."});
        trace.result = OperationResult::Found;
    }
    return trace;
}
