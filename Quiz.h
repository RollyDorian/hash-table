#pragma once

#include <cstddef>
#include <string>
#include <vector>

enum class QuestionType { Open, Multiple };

struct Question {
    std::string id;
    QuestionType type;
    std::vector<std::string> topics;
    int difficulty;
    std::string text;
    std::vector<std::string> options;
    std::vector<int> correct;
    std::vector<std::string> answers;
    std::string hint;
};

std::vector<Question> parseQuestions(const std::string& input);
bool isCorrect(const Question& question, const std::string& answer, const std::vector<int>& selected);
std::vector<Question> selectQuestions(const std::vector<Question>& questions,
    const std::string& topics, int maxDifficulty, std::size_t count);

enum class AnswerStatus { Empty, Correct, Incorrect };

// Хранит текущую попытку, принимает ответы и подсчитывает результат без участия FLTK.
class QuizSession {
public:
    void start(std::vector<Question> questions, bool control);
    const Question& currentQuestion() const;
    AnswerStatus submit(const std::string& answer, const std::vector<int>& selected);
    bool active() const;
    bool canUseTheory() const;
    bool isControl() const;
    std::size_t answeredCount() const;
    std::size_t totalCount() const;
    std::size_t correctCount() const;
    void finish();

private:
    std::vector<Question> questions_;
    std::size_t correctCount_ = 0;
    std::size_t answeredCount_ = 0;
    bool active_ = false;
    bool control_ = false;
};
