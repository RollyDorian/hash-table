#include "Quiz.h"

#include <algorithm>
#include <cctype>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>

namespace {
std::string trim(const std::string& value)
{
    const auto whitespace = [](unsigned char ch) { return std::isspace(ch) != 0; };
    const auto first = std::find_if_not(value.begin(), value.end(), whitespace);
    const auto last = std::find_if_not(value.rbegin(), value.rend(), whitespace).base();
    return first < last ? std::string(first, last) : std::string();
}

std::vector<std::string> splitList(const std::string& value)
{
    std::vector<std::string> values;
    std::istringstream input(value);
    std::string item;
    while (std::getline(input, item, ',')) {
        item = trim(item);
        if (item.empty()) throw std::invalid_argument(u8"Пустой элемент списка.");
        values.push_back(item);
    }
    if (values.empty() || value.back() == ',') throw std::invalid_argument(u8"Неполный список.");
    return values;
}

int number(const std::string& value)
{
    std::size_t parsed = 0;
    const auto result = std::stoi(value, &parsed);
    if (parsed != value.size()) throw std::invalid_argument(u8"Ожидалось целое число.");
    return result;
}

std::string unescape(const std::string& value)
{
    std::string result;
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '\\' && i + 1 < value.size()) {
            if (value[i + 1] == 'n') {
                result += '\n';
                ++i;
                continue;
            }
            if (value[i + 1] == '\\') ++i;
        }
        result += value[i];
    }
    return result;
}

void readField(Question& question, std::set<std::string>& fields, const std::string& line)
{
    const auto separator = line.find('=');
    if (separator == std::string::npos) throw std::invalid_argument(u8"Ожидалась строка поле=значение.");
    const auto key = trim(line.substr(0, separator));
    const auto value = trim(line.substr(separator + 1));
    if (value.empty()) throw std::invalid_argument(u8"Пустое поле: " + key);
    if (key == "answer") {
        question.answers.push_back(unescape(value));
        return;
    }
    if (key == "option") {
        question.options.push_back(unescape(value));
        return;
    }
    if (!fields.insert(key).second) throw std::invalid_argument(u8"Поле повторяется: " + key);

    if (key == "id") question.id = value;
    else if (key == "type") {
        if (value == "open") question.type = QuestionType::Open;
        else if (value == "multiple") question.type = QuestionType::Multiple;
        else throw std::invalid_argument(u8"Допустимые типы: open и multiple.");
    } else if (key == "topics") question.topics = splitList(value);
    else if (key == "difficulty") question.difficulty = number(value);
    else if (key == "text") question.text = unescape(value);
    else if (key == "hint") question.hint = unescape(value);
    else if (key == "correct") {
        for (const auto& item : splitList(value)) question.correct.push_back(number(item));
    } else throw std::invalid_argument(u8"Неизвестное поле: " + key);
}

void validate(const Question& question, const std::set<std::string>& fields)
{
    for (const char* key : {"id", "type", "topics", "difficulty", "text"}) {
        if (fields.count(key) == 0) throw std::invalid_argument(u8"Пропущено поле: " + std::string(key));
    }
    if (question.difficulty < 1 || question.difficulty > 3)
        throw std::invalid_argument(u8"Сложность должна быть от 1 до 3.");

    if (question.type == QuestionType::Open) {
        if (question.answers.empty() || !question.options.empty() || !question.correct.empty())
            throw std::invalid_argument(u8"Открытому вопросу нужны поля answer.");
        return;
    }
    if (!question.answers.empty() || question.options.size() < 5
        || question.options.size() > 9 || question.correct.empty()) {
        throw std::invalid_argument(u8"Для выбора нужны 5–9 вариантов и поле correct.");
    }
    std::set<int> unique;
    for (const int index : question.correct) {
        if (index < 1 || index > static_cast<int>(question.options.size()) || !unique.insert(index).second)
            throw std::invalid_argument(u8"Некорректный номер правильного ответа.");
    }
}
}

std::vector<Question> parseQuestions(const std::string& input)
{
    const auto bom = input.compare(0, 3, "\xef\xbb\xbf") == 0 ? 3 : 0;
    std::istringstream stream(input.substr(bom));
    std::vector<Question> result;
    std::set<std::string> ids;
    std::set<std::string> fields;
    Question current{};
    bool hasFields = false;
    auto finish = [&] {
        if (!hasFields) return;
        validate(current, fields);
        if (!ids.insert(current.id).second) throw std::invalid_argument(u8"Уже есть вопрос с таким id: " + current.id);
        result.push_back(std::move(current));
        current = Question{};
        fields.clear();
        hasFields = false;
    };
    std::string line;
    while (std::getline(stream, line)) {
        if (trim(line).empty()) finish();
        else {
            hasFields = true;
            readField(current, fields, line);
        }
    }
    finish();
    if (result.empty()) throw std::invalid_argument(u8"Банк вопросов пуст.");
    return result;
}

bool isCorrect(const Question& question, const std::string& answer, const std::vector<int>& selected)
{
    if (question.type == QuestionType::Open) {
        const auto value = trim(answer);
        return std::any_of(question.answers.begin(), question.answers.end(),
            [&value](const std::string& accepted) { return trim(accepted) == value; });
    }
    auto actual = selected;
    auto expected = question.correct;
    std::sort(actual.begin(), actual.end());
    std::sort(expected.begin(), expected.end());
    return actual == expected;
}

std::vector<Question> selectQuestions(const std::vector<Question>& questions,
    const std::string& topics, int maxDifficulty, std::size_t count)
{
    const auto filter = trim(topics);
    const auto wanted = filter.empty() ? std::vector<std::string>{} : splitList(filter);
    std::vector<Question> result;
    for (const auto& question : questions) {
        if (question.difficulty > maxDifficulty) continue;
        const auto matches = [&question](const std::string& topic) {
            return std::find(question.topics.begin(), question.topics.end(), topic) != question.topics.end();
        };
        if (wanted.empty() || std::any_of(wanted.begin(), wanted.end(), matches)) result.push_back(question);
    }
    std::mt19937 random(std::random_device{}());
    std::shuffle(result.begin(), result.end(), random);
    if (result.size() > count) result.resize(count);
    return result;
}
