#pragma once

#include "HashTable.h"

class DemoSession {
public:
    explicit DemoSession(std::size_t bucketCount);
    bool canStart() const;
    bool canGoBack() const;
    bool canGoForward() const;
    void start(Operation operation, int key);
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
