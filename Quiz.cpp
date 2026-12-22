#include "Quiz.h"

#include "Input.h"

#include <algorithm>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {
std::string trim(const std::string& value)
{
    constexpr char spaces[] = " \t\r\n\v\f";
    const std::size_t first = value.find_first_not_of(spaces);
    if (first == std::string::npos) {
        return {};
    }
    return value.substr(first, value.find_last_not_of(spaces) - first + 1);
}

std::vector<std::string> splitList(const std::string& value)
{
    std::vector<std::string> values;
    std::istringstream input(value);
    std::string item;
    while (std::getline(input, item, ',')) {
        item = trim(item);
        if (item.empty()) {
            throw std::invalid_argument(u8"Пустой элемент списка.");
        }
        values.push_back(item);
    }
    if (values.empty() || value.back() == ',') {
        throw std::invalid_argument(u8"Неполный список.");
    }
    return values;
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
            if (value[i + 1] == '\\') {
                ++i;
            }
        }
        result += value[i];
    }
    return result;
}

QuestionType parseType(const std::string& value)
{
    if (value == "open") {
        return QuestionType::Open;
    }
    if (value == "multiple") {
        return QuestionType::Multiple;
    }
    throw std::invalid_argument(u8"Допустимые типы: open и multiple.");
}

void readField(Question& question, std::set<std::string>& fields, const std::string& line)
{
    const std::size_t separator = line.find('=');
    if (separator == std::string::npos) {
        throw std::invalid_argument(u8"Ожидалась строка поле=значение.");
    }
    const std::string key = trim(line.substr(0, separator));
    const std::string value = trim(line.substr(separator + 1));
    if (value.empty()) {
        throw std::invalid_argument(u8"Пустое поле: " + key);
    }
    if (key == "answer") {
        question.answers.push_back(unescape(value));
        return;
    }
    if (key == "option") {
        question.options.push_back(unescape(value));
        return;
    }
    if (!fields.insert(key).second) {
        throw std::invalid_argument(u8"Поле повторяется: " + key);
    }

    if (key == "id") {
        question.id = value;
    } else if (key == "type") {
        question.type = parseType(value);
    } else if (key == "topics") {
        question.topics = splitList(value);
    } else if (key == "difficulty") {
        question.difficulty = parseInteger(value, 1, 3);
    } else if (key == "text") {
        question.text = unescape(value);
    } else if (key == "hint") {
        question.hint = unescape(value);
    } else if (key == "correct") {
        for (const std::string& item : splitList(value)) {
            question.correct.push_back(parseInteger(item, 1, 9));
        }
    } else {
        throw std::invalid_argument(u8"Неизвестное поле: " + key);
    }
}

void validate(const Question& question, const std::set<std::string>& fields)
{
    for (const char* field : {"id", "type", "topics", "difficulty", "text"}) {
        if (fields.count(field) == 0) {
            throw std::invalid_argument(u8"Пропущено поле: " + std::string(field));
        }
    }
    if (question.type == QuestionType::Open) {
        if (question.answers.empty() || !question.options.empty() || !question.correct.empty()) {
            throw std::invalid_argument(u8"Открытому вопросу нужны поля answer.");
        }
        return;
    }
    if (!question.answers.empty() || question.options.size() < 5
        || question.options.size() > 9 || question.correct.empty()) {
        throw std::invalid_argument(u8"Для выбора нужны 5–9 вариантов и поле correct.");
    }

    std::set<int> unique;
    for (const int index : question.correct) {
        if (index > static_cast<int>(question.options.size()) || !unique.insert(index).second) {
            throw std::invalid_argument(u8"Некорректный номер правильного ответа.");
        }
    }
}

Question parseQuestion(const std::vector<std::string>& lines)
{
    Question question{};
    std::set<std::string> fields;
    for (const std::string& line : lines) {
        readField(question, fields, line);
    }
    validate(question, fields);
    return question;
}

void addQuestion(const std::vector<std::string>& lines, std::vector<Question>& bank, std::set<std::string>& ids)
{
    if (lines.empty()) {
        return;
    }
    Question question = parseQuestion(lines);
    if (!ids.insert(question.id).second) {
        throw std::invalid_argument(u8"Уже есть вопрос с таким id: " + question.id);
    }
    bank.push_back(std::move(question));
}

bool matchesTopics(const Question& question, const std::vector<std::string>& topics)
{
    if (topics.empty()) {
        return true;
    }
    for (const std::string& topic : topics) {
        if (std::find(question.topics.begin(), question.topics.end(), topic) != question.topics.end()) {
            return true;
        }
    }
    return false;
}
}

std::vector<Question> parseQuestions(const std::string& input)
{
    const std::size_t beginning = input.compare(0, 3, "\xef\xbb\xbf") == 0 ? 3 : 0;
    std::istringstream stream(input.substr(beginning));
    std::vector<Question> bank;
    std::set<std::string> ids;
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(stream, line)) {
        if (trim(line).empty()) {
            addQuestion(lines, bank, ids);
            lines.clear();
        } else {
            lines.push_back(line);
        }
    }
    addQuestion(lines, bank, ids);
    if (bank.empty()) {
        throw std::invalid_argument(u8"Банк вопросов пуст.");
    }
    return bank;
}

bool isCorrect(const Question& question, const std::string& answer, const std::vector<int>& selected)
{
    if (question.type == QuestionType::Open) {
        const std::string value = trim(answer);
        for (const std::string& accepted : question.answers) {
            if (trim(accepted) == value) {
                return true;
            }
        }
        return false;
    }
    std::vector<int> actual = selected;
    std::vector<int> expected = question.correct;
    std::sort(actual.begin(), actual.end());
    std::sort(expected.begin(), expected.end());
    return actual == expected;
}

std::vector<Question> selectQuestions(const std::vector<Question>& questions,
    const std::string& topics, int maxDifficulty, std::size_t count)
{
    const std::string filter = trim(topics);
    std::vector<std::string> wanted;
    if (!filter.empty()) {
        wanted = splitList(filter);
    }

    std::vector<Question> result;
    for (const Question& question : questions) {
        if (question.difficulty <= maxDifficulty && matchesTopics(question, wanted)) {
            result.push_back(question);
        }
    }
    std::mt19937 random(std::random_device{}());
    std::shuffle(result.begin(), result.end(), random);
    if (result.size() > count) {
        result.resize(count);
    }
    return result;
}

void QuizSession::start(std::vector<Question> questions, bool control)
{
    questions_ = std::move(questions);
    correctCount_ = 0;
    answeredCount_ = 0;
    control_ = control;
    active_ = !questions_.empty();
}

const Question& QuizSession::currentQuestion() const
{
    if (!active_) {
        throw std::logic_error(u8"Нет активного вопроса.");
    }
    return questions_.at(answeredCount_);
}

AnswerStatus QuizSession::submit(const std::string& answer, const std::vector<int>& selected)
{
    const Question& question = currentQuestion();
    if ((question.type == QuestionType::Open && trim(answer).empty())
        || (question.type == QuestionType::Multiple && selected.empty())) {
        return AnswerStatus::Empty;
    }

    const bool correct = isCorrect(question, answer, selected);
    if (correct) {
        ++correctCount_;
    }
    ++answeredCount_;
    if (answeredCount_ == questions_.size()) {
        finish();
    }
    return correct ? AnswerStatus::Correct : AnswerStatus::Incorrect;
}

bool QuizSession::active() const
{
    return active_;
}

bool QuizSession::canUseTheory() const
{
    return active_ && !control_;
}

bool QuizSession::isControl() const
{
    return control_;
}

std::size_t QuizSession::answeredCount() const
{
    return answeredCount_;
}

std::size_t QuizSession::totalCount() const
{
    return questions_.size();
}

std::size_t QuizSession::correctCount() const
{
    return correctCount_;
}

void QuizSession::finish()
{
    active_ = false;
}
