#include "FileUtils.h"

#include <windows.h>
#include <algorithm>
#include <ctime>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace {
std::wstring widePath(const std::string& path)
{
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.c_str(), -1, nullptr, 0);
    if (size == 0) {
        throw std::runtime_error(u8"Некорректный путь: " + path);
    }
    std::wstring result(size, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.c_str(), -1, &result[0], size);
    result.pop_back();
    return result;
}

std::string utf8Path(const std::wstring& path)
{
    const int size = WideCharToMultiByte(CP_UTF8, 0, path.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (size == 0) {
        throw std::runtime_error(u8"Не удалось прочитать путь к файлу.");
    }
    std::string result(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, path.c_str(), -1, &result[0], size, nullptr, nullptr);
    result.pop_back();
    std::replace(result.begin(), result.end(), '\\', '/');
    return result;
}

void writeText(const std::string& path, const std::string& text, std::ios::openmode mode)
{
    std::ofstream output(widePath(path).c_str(), std::ios::binary | mode);
    output << text;
    output.close();
    if (!output) {
        throw std::runtime_error(u8"Не удалось записать файл: " + path);
    }
}

std::string utcTimestamp()
{
    const std::time_t now = std::time(nullptr);
    std::tm time{};
    char date[32]{};
    if (gmtime_s(&time, &now) != 0 || !std::strftime(date, sizeof date, "%Y-%m-%dT%H:%M:%SZ", &time)) {
        throw std::runtime_error(u8"Не удалось получить дату результата.");
    }
    return date;
}
}

std::string Files::dataDirectory()
{
    std::wstring path(32768, L'\0');
    const DWORD size = GetModuleFileNameW(nullptr, &path[0], static_cast<DWORD>(path.size()));
    if (size == 0 || size >= path.size()) {
        throw std::runtime_error(u8"Не удалось определить папку программы.");
    }
    path.resize(size);
    return utf8Path(path.substr(0, path.find_last_of(L"\\/") + 1)) + "data/";
}

std::string Files::read(const std::string& path)
{
    std::ifstream input(widePath(path).c_str(), std::ios::binary);
    if (!input) {
        throw std::runtime_error(u8"Не удалось открыть файл: " + path);
    }
    const std::string text((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    if (input.bad()) {
        throw std::runtime_error(u8"Не удалось прочитать файл: " + path);
    }
    return text;
}

void Files::write(const std::string& path, const std::string& text)
{
    writeText(path, text, std::ios::trunc);
}

std::string Files::resultsPath()
{
    std::wstring path(32768, L'\0');
    const DWORD size = GetEnvironmentVariableW(L"LOCALAPPDATA", &path[0], static_cast<DWORD>(path.size()));
    if (size == 0 || size >= path.size()) {
        throw std::runtime_error(u8"Папка результатов недоступна.");
    }
    path.resize(size);
    path += L"\\HashTableCourse";
    if (!CreateDirectoryW(path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        throw std::runtime_error(u8"Не удалось создать папку результатов.");
    }
    return utf8Path(path) + "/results.tsv";
}

void Files::appendResult(const std::string& path, const std::string& bankName,
    std::size_t total, std::size_t correct)
{
    std::string name = bankName;
    for (char& character : name) {
        if (character == '\t' || character == '\r' || character == '\n') {
            character = ' ';
        }
    }
    const std::string line = utcTimestamp() + '\t' + name + '\t'
        + std::to_string(total) + '\t' + std::to_string(correct) + '\n';
    writeText(path, line, std::ios::app);
}
