#pragma once

#include <climits>

namespace AppSettings {
constexpr int initialBucketCount = 5;
constexpr int minimumKey = INT_MIN;
constexpr int maximumKey = INT_MAX;

constexpr int initialQuestionCount = 8;
constexpr int maximumQuestionCount = 999;
constexpr int maximumMinutes = 180;
constexpr int initialDifficultyIndex = 2;
constexpr int initialModeIndex = 0; // 0 — обучение, 1 — контроль.

constexpr char emptyBucket[] = u8"∅";
constexpr char chainArrow[] = u8"  →  ";
constexpr int activeBucketColor = 4;
constexpr char demoTopic[] = "ops";
}
