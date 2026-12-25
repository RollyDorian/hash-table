#pragma once

#include "HashTable.h"

// Пробелы по краям разрешены. Остальные символы должны задавать целое число в указанном диапазоне.
int parseInteger(const std::string& text, int minimum, int maximum);
Key parseKey(const std::string& text, KeyType type);
