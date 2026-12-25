#pragma once

#include "HashTable.h"

class DemoSession {
public:
    explicit DemoSession(int bucketCount);
    bool canStart() const;
    bool canGoBack() const;
    bool canGoForward() const;
    // Вычисляет трассу один раз и показывает её исходный снимок.
    void start(Operation operation, const Key& key);
    void next();
    void previous();
    void restart();
    void finish();
    const DemoStep& currentStep() const;
    std::size_t stepNumber() const;
    std::size_t stepCount() const;

private:
    HashTable table_;
    std::vector<DemoStep> steps_;
    std::size_t stepIndex_ = 0;
};
