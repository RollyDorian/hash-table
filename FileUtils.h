#pragma once

#include <cstddef>
#include <string>

namespace Files {
std::string dataDirectory();
std::string read(const std::string& path);
void write(const std::string& path, const std::string& text);
std::string resultsPath();

// Добавляет одну запись о завершённой попытке в журнал TSV.
void appendResult(const std::string& path, const std::string& bankName,
    std::size_t total, std::size_t correct);
}
