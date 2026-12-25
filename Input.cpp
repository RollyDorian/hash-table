#include "Input.h"

#include "AppSettings.h"

#include <stdexcept>

int parseInteger(const std::string& text, int minimum, int maximum)
{
    const std::string message = u8"Введите целое число от " + std::to_string(minimum)
        + u8" до " + std::to_string(maximum) + '.';
    int number = 0;
    std::size_t position = 0;
    try {
        number = std::stoi(text, &position);
    } catch (const std::invalid_argument&) {
        throw std::invalid_argument(message);
    } catch (const std::out_of_range&) {
        throw std::invalid_argument(message);
    }

    if (text.find_first_not_of(" \t\r\n\v\f", position) != std::string::npos
        || number < minimum || number > maximum) {
        throw std::invalid_argument(message);
    }
    return number;
}

namespace {
std::string normalizeDecimal(const std::string& text)
{
    constexpr char whitespace[] = " \t\r\n\v\f";
    constexpr char digits[] = "0123456789";
    const std::string message = u8"Введите десятичное число, например -2,5 или 0.125.";
    const auto first = text.find_first_not_of(whitespace);
    if (first == std::string::npos) {
        throw std::invalid_argument(message);
    }

    const auto last = text.find_last_not_of(whitespace);
    const bool negative = text[first] == '-';
    const auto start = first + (negative || text[first] == '+');
    const std::string magnitude = text.substr(start, last + 1 - start);
    const auto separator = magnitude.find_first_of(".,");
    const std::string whole = magnitude.substr(0, separator);
    std::string fraction;
    if (separator != std::string::npos) {
        fraction = magnitude.substr(separator + 1);
    }
    if ((whole.empty() && fraction.empty()) || whole.find_first_not_of(digits) != std::string::npos
        || fraction.find_first_not_of(digits) != std::string::npos) {
        throw std::invalid_argument(message);
    }

    const auto nonzeroWhole = whole.find_first_not_of('0');
    const auto nonzeroFraction = fraction.find_last_not_of('0');
    const bool nonzero = nonzeroWhole != std::string::npos || nonzeroFraction != std::string::npos;
    const std::string sign = negative && nonzero ? "-" : "";
    const std::string integerPart = nonzeroWhole == std::string::npos ? "0" : whole.substr(nonzeroWhole);
    const std::string fractionalPart = nonzeroFraction == std::string::npos ? "0"
        : fraction.substr(0, nonzeroFraction + 1);
    return sign + integerPart + '.' + fractionalPart;
}
}

Key parseKey(const std::string& text, KeyType type)
{
    switch (type) {
    case KeyType::Integer:
        return parseInteger(text, AppSettings::minimumKey, AppSettings::maximumKey);
    case KeyType::Decimal:
        return Key(type, normalizeDecimal(text));
    case KeyType::Text:
        if (text.empty()) {
            throw std::invalid_argument(u8"Введите непустую строку.");
        }
        for (const unsigned char character : text) {
            if (character < 32 || character == 127) {
                throw std::invalid_argument(u8"Введите строку без управляющих символов.");
            }
        }
        return Key(type, text);
    }
    throw std::invalid_argument(u8"Выберите тип ключа.");
}
