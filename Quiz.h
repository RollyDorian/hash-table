#pragma once
#include <string>
#include <vector>
#include <cstddef>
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
std::vector<Question> selectQuestions(const std::vector<Question>& questions, const std::string& topics, int maxDifficulty, std::size_t count);
