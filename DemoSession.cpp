#include "DemoSession.h"

DemoSession::DemoSession(std::size_t bucketCount) : table_(bucketCount)
{
    steps_.push_back({Buckets(bucketCount), {}, u8"Введите целый ключ и выберите операцию."});
}

bool DemoSession::canStart() const { return !canGoForward(); }
bool DemoSession::canGoBack() const { return stepIndex_ > 0; }
bool DemoSession::canGoForward() const { return stepIndex_ + 1 < steps_.size(); }

void DemoSession::start(Operation operation, int key)
{
    if (canStart()) {
        steps_ = table_.execute(operation, key).steps;
        stepIndex_ = 0;
    }
}

void DemoSession::next() { if (canGoForward()) { ++stepIndex_; } }
void DemoSession::previous() { if (canGoBack()) { --stepIndex_; } }
void DemoSession::restart() { stepIndex_ = 0; }
void DemoSession::finish() { stepIndex_ = steps_.size() - 1; }
const DemoStep& DemoSession::currentStep() const { return steps_[stepIndex_]; }
std::size_t DemoSession::stepNumber() const { return stepIndex_ + 1; }
std::size_t DemoSession::stepCount() const { return steps_.size(); }
