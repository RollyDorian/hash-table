#include "HashTable.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

Key::Key(int number) : type_(KeyType::Integer), number_(number) {}

Key::Key(KeyType type, std::string text) : type_(type), text_(std::move(text)) {}

bool Key::operator==(const Key& other) const
{
    return type_ == other.type_ && number_ == other.number_ && text_ == other.text_;
}

std::string Key::label() const
{
    if (type_ == KeyType::Integer) {
        return std::to_string(number_);
    }
    if (type_ == KeyType::Decimal) {
        return text_;
    }
    std::string quoted = "\"";
    for (const char character : text_) {
        if (character == '"' || character == '\\') {
            quoted += '\\';
        }
        quoted += character;
    }
    return quoted + '"';
}

std::uint64_t Key::hashText() const
{
    std::uint64_t hash = type_ == KeyType::Decimal ? 1 : 2;
    for (const char character : text_) {
        hash = hash * 31 + static_cast<unsigned char>(character);
    }
    return hash;
}

std::int64_t Key::integerRemainder(std::size_t bucketCount) const
{
    return number_ % static_cast<std::int64_t>(bucketCount);
}

HashTable::HashTable(int bucketCount)
{
    if (bucketCount <= 0) {
        throw std::invalid_argument(u8"Число корзин должно быть положительным.");
    }
    buckets_.resize(static_cast<std::size_t>(bucketCount));
}

std::size_t HashTable::indexFor(const Key& key, std::size_t bucketCount)
{
    if (key.type_ != KeyType::Integer) {
        return static_cast<std::size_t>(key.hashText() % bucketCount);
    }
    std::int64_t remainder = key.integerRemainder(bucketCount);
    if (remainder < 0) {
        remainder += static_cast<std::int64_t>(bucketCount);
    }
    return static_cast<std::size_t>(remainder);
}

std::string HashTable::describeIndex(const Key& key, std::size_t bucketCount, std::size_t index)
{
    const std::string count = std::to_string(bucketCount);
    std::string calculation;
    if (key.type_ == KeyType::Integer) {
        const auto remainder = key.integerRemainder(bucketCount);
        calculation = key.label() + " % " + count + " = " + std::to_string(remainder);
        if (remainder < 0) {
            calculation += u8". Прибавляем " + count;
        }
    } else {
        const std::string hash = std::to_string(key.hashText());
        calculation = u8"Хеш ключа " + key.label() + ": " + hash
            + ". " + hash + " % " + count + " = " + std::to_string(index);
    }
    return calculation + u8". Индекс корзины: " + std::to_string(index) + '.';
}

std::size_t HashTable::traceChain(OperationTrace& trace, std::size_t bucketIndex, const Key& key) const
{
    // Если совпадения нет, позиция в конце обхода равна длине цепочки.
    std::size_t position = 0;
    for (const Key& currentKey : buckets_[bucketIndex]) {
        const Highlight element{Highlight::Kind::Element, bucketIndex, position};
        const std::string explanation = u8"Сравниваем " + key.label() + u8" и " + currentKey.label();
        trace.steps.push_back({buckets_, element, explanation});
        if (currentKey == key) {
            break;
        }
        ++position;
    }
    return position;
}

void HashTable::insertKey(OperationTrace& trace, Highlight bucket, const Key& key)
{
    const std::size_t bucketCount = buckets_.size();
    // Округляем 75 % вниз без умножения размера таблицы.
    const std::size_t limit = bucketCount - bucketCount / 4 - (bucketCount % 4 != 0);
    Buckets updated;
    if (keyCount_ == limit) {
        if (bucketCount > buckets_.max_size() / 2) {
            throw std::length_error(u8"Достигнут максимальный размер таблицы.");
        }
        const std::size_t newCount = bucketCount * 2;
        trace.steps.push_back({buckets_, {}, u8"При вставке заполнение превысит 75 %. Расширяем таблицу: "
            + std::to_string(bucketCount) + u8" → " + std::to_string(newCount) + u8" корзин."});
        updated.resize(newCount);
        for (const auto& chain : buckets_) {
            for (const Key& existing : chain) {
                updated[indexFor(existing, newCount)].push_back(existing);
            }
        }
        trace.steps.push_back({updated, {}, u8"Перехеширование: пересчитали индексы всех ключей "
            u8"и перенесли их в новые цепочки."});
        bucket.bucket = indexFor(key, newCount);
        trace.steps.push_back({updated, bucket, describeIndex(key, newCount, bucket.bucket)});
    } else {
        updated = buckets_;
    }

    auto& chain = updated[bucket.bucket];
    chain.push_back(key);
    const Highlight inserted{Highlight::Kind::Element, bucket.bucket, chain.size() - 1};
    trace.steps.push_back({updated, inserted, u8"Добавляем ключ в конец цепочки."});
    buckets_.swap(updated);
    ++keyCount_;
    trace.result = OperationResult::Inserted;
}

void HashTable::removeKey(OperationTrace& trace, std::size_t bucketIndex, const Key& key)
{
    Buckets updated = buckets_;
    auto& chain = updated[bucketIndex];
    const auto element = std::find(chain.begin(), chain.end(), key);
    chain.erase(element);
    const Highlight bucket{Highlight::Kind::Bucket, bucketIndex};
    trace.steps.push_back({updated, bucket, u8"Удаляем ключ из цепочки."});
    buckets_.swap(updated);
    --keyCount_;
    trace.result = OperationResult::Removed;
}

OperationTrace HashTable::execute(Operation operation, const Key& key)
{
    OperationTrace trace;
    trace.steps.push_back({buckets_, {}, u8"Исходное состояние таблицы."});

    const std::size_t bucketCount = buckets_.size();
    const std::size_t bucketIndex = indexFor(key, bucketCount);
    const Highlight bucket{Highlight::Kind::Bucket, bucketIndex};
    trace.steps.push_back({buckets_, bucket, describeIndex(key, bucketCount, bucketIndex)});

    const auto& chain = buckets_[bucketIndex];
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
