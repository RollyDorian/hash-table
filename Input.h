#pragma once

#include <string>

// Пробелы по краям разрешены. Остальные символы должны задавать целое число в указанном диапазоне.
int parseInteger(const std::string& text, int minimum, int maximum);
