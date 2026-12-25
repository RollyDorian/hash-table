#include "DemoSession.h"

#include <utility>

DemoSession::DemoSession(int bucketCount) : table_(bucketCount)
{
    steps_.push_back({Buckets(static_cast<std::size_t>(bucketCount)), {},
        u8"Выберите тип ключа, введите значение и выберите операцию."});
}

bool DemoSession::canStart() const
{
    return !canGoForward();
}

bool DemoSession::canGoBack() const
{
    return stepIndex_ > 0;
}

bool DemoSession::canGoForward() const
{
    return stepIndex_ < steps_.size() - 1;
}

void DemoSession::start(Operation operation, const Key& key)
{
    if (!canStart()) {
        return;
    }
    OperationTrace trace = table_.execute(operation, key);
    steps_ = std::move(trace.steps);
    stepIndex_ = 0;
}

void DemoSession::next()
{
    if (canGoForward()) {
        ++stepIndex_;
    }
}

void DemoSession::previous()
{
    if (canGoBack()) {
        --stepIndex_;
    }
}

void DemoSession::restart()
{
    stepIndex_ = 0;
}

void DemoSession::finish()
{
    stepIndex_ = steps_.size() - 1;
}

const DemoStep& DemoSession::currentStep() const
{
    return steps_[stepIndex_];
}

std::size_t DemoSession::stepNumber() const
{
    return stepIndex_ + 1;
}

std::size_t DemoSession::stepCount() const
{
    return steps_.size();
}
