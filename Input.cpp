#include "Input.h"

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
