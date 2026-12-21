#include "Bank.h"
#include "DemoSession.h"
#include "Quiz.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace {
void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

void testDemo()
{
    DemoSession demo(5);
    demo.start(Operation::Insert, 2);
    require(demo.currentStep().snapshot[2].empty(), "first snapshot");
    demo.finish();
    demo.start(Operation::Insert, 7);
    demo.next();
    require(demo.currentStep().highlight.bucket == 2, "bucket index");
    demo.next();
    require(demo.currentStep().explanation.find(u8"Коллизия") == 0, "collision explanation");
    demo.previous();
    require(demo.stepNumber() == 2, "back one step");
    demo.restart();
    require(demo.stepNumber() == 1, "restart");
    demo.finish();
    require(demo.currentStep().snapshot[2] == std::list<int>({2, 7}), "collision chain");
    demo.start(Operation::Remove, 2);
    demo.finish();
    require(demo.currentStep().snapshot[2] == std::list<int>({7}), "remove chain head");

    HashTable table(5);
    require(table.execute(Operation::Insert, -3).steps.back().snapshot[2].front() == -3, "negative key");
    require(table.execute(Operation::Insert, -3).result == OperationResult::Duplicate, "duplicate");
    require(table.execute(Operation::Search, -3).result == OperationResult::Found, "found");
    require(table.execute(Operation::Search, 13).result == OperationResult::NotFound, "not found");
}

void testQuiz(const std::string& plaintext)
{
    const auto questions = parseQuestions(plaintext);
    require(questions.size() == 12, "default bank count");
    require(isCorrect(questions[0], " 5 ", {}), "open question");
    require(isCorrect(questions[3], "", {4, 1}), "multi-select unordered");
    require(!isCorrect(questions[3], "", {1}), "incomplete multi-select");
    const auto subset = selectQuestions(questions, "collision", 1, 10);
    require(subset.size() == 1 && subset.front().id == "q04", "filter by topic and difficulty");
}

void testBank(const std::string& plaintext)
{
    const auto encrypted = encryptBank(plaintext, "test-password");
    require(decryptBank(encrypted, "test-password") == plaintext, "bank round trip");
    bool rejected = false;
    try { decryptBank(encrypted, "wrong-password"); }
    catch (const std::exception&) { rejected = true; }
    require(rejected, "wrong password accepted");
}
}

int wmain(int argc, wchar_t** argv)
{
    if (argc != 2) return 2;
    try {
        std::ifstream input(argv[1], std::ios::binary);
        require(static_cast<bool>(input), "cannot open sample bank");
        const std::string plaintext((std::istreambuf_iterator<char>(input)), {});
        testDemo();
        testQuiz(plaintext);
        testBank(plaintext);
        std::cout << "Course core tests passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
