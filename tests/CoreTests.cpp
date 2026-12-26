#include "Bank.h"
#include "DemoSession.h"
#include "FileUtils.h"
#include "Input.h"
#include "Quiz.h"
#include "Theory.h"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>

namespace {
void require(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template<class Action>
void requireError(Action action, const char* message)
{
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error(message);
}

std::string readFixture(const wchar_t* path)
{
    std::ifstream input(path, std::ios::binary);
    require(static_cast<bool>(input), "cannot open test fixture");
    return std::string(std::istreambuf_iterator<char>(input), {});
}

void testDemo()
{
    DemoSession demo(5);
    demo.previous();
    require(demo.canStart() && demo.stepNumber() == 1, "initial snapshot");

    demo.start(Operation::Insert, 2);
    require(demo.currentStep().snapshot[2].empty(), "first snapshot");
    demo.finish();
    demo.start(Operation::Insert, 7);
    demo.next();
    require(demo.currentStep().highlight.bucket == 2, "bucket index");
    require(!demo.canStart(), "operation allowed on intermediate step");
    demo.start(Operation::Insert, 9);
    require(demo.stepNumber() == 2, "attempt changed current step");
    demo.next();
    require(demo.currentStep().explanation.find(u8"Коллизия") == 0, "collision explanation");
    demo.previous();
    require(demo.stepNumber() == 2, "back one step");
    demo.restart();
    require(demo.stepNumber() == 1, "restart");
    demo.finish();
    demo.next();
    require(demo.stepNumber() == demo.stepCount(), "next after final step");
    require(demo.currentStep().snapshot[2] == std::list<Key>({2, 7}), "collision chain");
    require(demo.currentStep().snapshot[4].empty(), "blocked operation modified real table");

    demo.start(Operation::Search, 7);
    demo.finish();
    require(demo.currentStep().highlight.element == 1, "second key found");
    demo.start(Operation::Remove, 2);
    demo.finish();
    require(demo.currentStep().snapshot[2] == std::list<Key>{Key(7)}, "remove chain head");
}

void testHashTable()
{
    requireError([] { HashTable table(0); }, "zero buckets accepted");
    requireError([] { HashTable table(-1); }, "negative bucket count accepted");
    HashTable table(5);
    table.execute(Operation::Insert, 2);
    table.execute(Operation::Insert, 7);
    const OperationTrace negative = table.execute(Operation::Insert, -3);
    require(negative.steps[1].highlight.bucket == 2, "negative index");
    require(negative.steps[1].explanation.find("-3 % 5") != std::string::npos, "negative calculation");
    require(negative.steps.back().snapshot[2] == std::list<Key>({2, 7, -3}), "three colliding keys");

    for (const int key : {INT_MIN, INT_MAX, 0}) {
        const OperationTrace trace = table.execute(Operation::Search, key);
        require(trace.steps[1].highlight.bucket < 5, "index out of range");
    }
    require(table.execute(Operation::Insert, 7).result == OperationResult::Duplicate, "duplicate");
    const OperationTrace found = table.execute(Operation::Search, 7);
    require(found.result == OperationResult::Found && found.steps.size() == 5, "search comparisons");
    const OperationTrace missing = table.execute(Operation::Search, 12);
    require(missing.result == OperationResult::NotFound && missing.steps.size() == 6, "missing comparisons");
    require(table.execute(Operation::Remove, 12).steps.back().snapshot[2] == std::list<Key>({2, 7, -3}),
        "missing removal changed chain");
    require(table.execute(Operation::Remove, 7).steps.back().snapshot[2] == std::list<Key>({2, -3}), "remove middle");
    require(table.execute(Operation::Remove, -3).steps.back().snapshot[2] == std::list<Key>{Key(2)}, "remove tail");
    require(table.execute(Operation::Remove, 2).steps.back().snapshot[2].empty(), "remove only key");
}

void testTypedKeysAndGrowth()
{
    const Key decimal = parseKey(" +002,500 ", KeyType::Decimal);
    const Key sameDecimal = parseKey("2.50", KeyType::Decimal);
    const Key text = parseKey("2", KeyType::Text);
    const Key wholeDecimal = parseKey("2.0", KeyType::Decimal);
    const Key russian = parseKey(u8"учебный ключ", KeyType::Text);
    require(decimal == sameDecimal && decimal.label() == "2.5", "normalizing decimal");
    require(parseKey("-0,000", KeyType::Decimal) == parseKey("0", KeyType::Decimal), "signed zero");
    require(parseKey("-.25", KeyType::Decimal).label() == "-0.25", "negative decimal");
    require(text != wholeDecimal && text != 2 && wholeDecimal != 2, "key types must be distinct");
    require(parseKey(" x ", KeyType::Text) != parseKey("x", KeyType::Text), "string whitespace");
    require(parseKey("X", KeyType::Text) != parseKey("x", KeyType::Text), "string case");
    for (const char* invalid : {"", "+", ".", "1,2.3", "12x", "nan", "inf"}) {
        requireError([invalid] { parseKey(invalid, KeyType::Decimal); }, "invalid decimal accepted");
    }
    requireError([] { parseKey("", KeyType::Text); }, "empty string accepted");

    HashTable table(5);
    for (const Key& key : {Key(2), decimal, text}) {
        require(table.execute(Operation::Insert, key).result == OperationResult::Inserted, "typed insertion");
    }
    const auto duplicate = table.execute(Operation::Insert, sameDecimal);
    require(duplicate.result == OperationResult::Duplicate && duplicate.steps.back().snapshot.size() == 5,
        "a duplicate triggered expansion");
    const auto growth = table.execute(Operation::Insert, russian);
    require(growth.steps.front().snapshot.size() == 5 && growth.steps.back().snapshot.size() == 10,
        "expected old and new capacities in one trace");
    require(std::any_of(growth.steps.begin(), growth.steps.end(), [](const DemoStep& step) {
        return step.explanation.find(u8"Перехеширование") == 0;
    }), "no rehashing explanation");
    const auto moved = table.execute(Operation::Search, russian);
    require(moved.result == OperationResult::Found
        && growth.steps.back().highlight.bucket == moved.steps[1].highlight.bucket, "new key in wrong bucket");
    for (const Key& key : {wholeDecimal, Key(7), Key(-3), Key(INT_MIN)}) {
        table.execute(Operation::Insert, key);
    }
    for (const Key& key : {Key(2), sameDecimal, text, wholeDecimal, russian, Key(7), Key(-3), Key(INT_MIN)}) {
        const auto search = table.execute(Operation::Search, key);
        require(search.result == OperationResult::Found && search.steps.back().snapshot.size() == 20,
            "key lost after repeated growth");
    }
    for (const Key& key : {text, wholeDecimal, sameDecimal}) {
        require(table.execute(Operation::Remove, key).result == OperationResult::Removed, "typed removal");
    }
    require(table.execute(Operation::Search, 2).result == OperationResult::Found, "removed integer of same value");
    require(table.execute(Operation::Search, decimal).result == OperationResult::NotFound, "decimal not removed");
}

void testInputAndTheory()
{
    require(parseInteger(" -3 \t", -5, 5) == -3, "whitespace");
    require(parseInteger(std::to_string(INT_MIN), INT_MIN, INT_MAX) == INT_MIN, "INT_MIN input");
    for (const char* invalid : {"", "abc", "12x", "9999999999999", "8"}) {
        requireError([invalid] { parseInteger(invalid, -5, 5); }, "invalid input accepted");
    }

    const Theory theory("\xef\xbb\xbf" "intro\tFirst\tone.html\r\n"
        "intro\tFirst\ttwo.html\r\nops\tOperations\tthree.html");
    require(theory.pageCount() == 3 && theory.sectionStarts().size() == 2, "theory sections");
    require(theory.firstPage("ops") == 2 && theory.pageForFile("two.html") == 1, "page navigation");
    require(theory.firstPage("absent") == theory.pageCount(), "missing section");
    requireError([] { Theory contents(""); }, "empty catalog accepted");
    requireError([] { Theory contents("intro\tFirst\t"); }, "incomplete catalog accepted");
    requireError([] { Theory contents("intro\tFirst\tone.html\na\tA\tone.html"); }, "duplicate page accepted");
}

void testParser()
{
    const std::string basic = "id=test\ntype=open\ntopics=hash\ndifficulty=1\ntext=Line\\nTwo\nanswer=5";
    std::string crlf = "\xef\xbb\xbf";
    for (const char ch : basic) {
        if (ch == '\n') {
            crlf += '\r';
        }
        crlf += ch;
    }
    require(parseQuestions(crlf).front().text == "Line\nTwo", "BOM, CRLF and final block");
    requireError([] { parseQuestions("id=broken"); }, "missing fields accepted");
    requireError([&] { parseQuestions(basic + "\n\n" + basic); }, "duplicate id accepted");
    std::string wrongDifficulty = basic;
    wrongDifficulty[wrongDifficulty.find("difficulty=1") + 11] = '4';
    requireError([&] { parseQuestions(wrongDifficulty); }, "difficulty 4 accepted");
    wrongDifficulty[wrongDifficulty.find("difficulty=4") + 11] = '0';
    requireError([&] { parseQuestions(wrongDifficulty); }, "difficulty 0 accepted");

    std::string multiple = "id=select\ntype=multiple\ntopics=hash\ndifficulty=1\ntext=Select";
    for (int i = 1; i <= 10; ++i) {
        multiple += "\noption=" + std::to_string(i);
        if (i == 4 || i == 10) {
            requireError([&] { parseQuestions(multiple + "\ncorrect=1"); }, "option count accepted");
        } else if (i == 5) {
            requireError([&] { parseQuestions(multiple + "\ncorrect=6"); }, "option index accepted");
            requireError([&] { parseQuestions(multiple + "\ncorrect=1,1"); }, "duplicate option index accepted");
        }
    }
}

void testQuiz(const std::string& plaintext)
{
    const std::vector<Question> questions = parseQuestions(plaintext);
    require(questions.size() == 12, "default bank count");
    require(isCorrect(questions[0], " 5 ", {}), "open question");
    require(isCorrect(questions[3], "", {4, 1}), "multi-select unordered");
    require(!isCorrect(questions[3], "", {1}), "incomplete multi-select");
    require(!isCorrect(questions[3], "", {1, 4, 2}), "extra choice");
    const std::vector<Question> subset = selectQuestions(questions, "collision,absent", 1, 10);
    require(subset.size() == 1 && subset.front().id == "q04", "filter by topic and difficulty");
    require(selectQuestions(questions, "", 3, 30).size() == questions.size(), "all topics");
    require(selectQuestions(questions, "absent", 3, 1).empty(), "no matching topics");

    QuizSession quiz;
    quiz.start({questions[0], questions[3]}, false);
    require(quiz.active() && quiz.canUseTheory(), "learning mode");
    require(quiz.submit(" \t ", {}) == AnswerStatus::Empty && quiz.answeredCount() == 0, "blank answer counted");
    require(quiz.submit("5", {}) == AnswerStatus::Correct && quiz.currentQuestion().id == "q04", "advance question");
    require(quiz.submit("", {}) == AnswerStatus::Empty, "empty selection counted");
    require(quiz.submit("", {4, 1}) == AnswerStatus::Correct, "selection");
    require(!quiz.active() && !quiz.canUseTheory() && quiz.correctCount() == 2, "finished session");
    quiz.start({questions[0]}, true);
    require(!quiz.canUseTheory() && quiz.correctCount() == 0, "control or reset");
    quiz.finish();
    require(!quiz.active() && quiz.answeredCount() == 0, "timed finish before answer");
}

void testBank(const std::string& plaintext, const std::string& baseline)
{
    const std::string encrypted = encryptBank(plaintext, "test-password");
    require(decryptBank(encrypted, "test-password") == plaintext, "bank round trip");
    requireError([&] { decryptBank(encrypted, "wrong-password"); }, "wrong password accepted");
    std::string damaged = encrypted;
    damaged[damaged.size() / 2] = damaged[damaged.size() / 2] == 'A' ? 'B' : 'A';
    requireError([&] { decryptBank(damaged, "test-password"); }, "damaged bank accepted");
    requireError([] { decryptBank("BANK1\n?", "password"); }, "invalid Base64 accepted");

    testQuiz(decryptBank(baseline, sampleBankPassword));
    damaged = baseline;
    if (damaged.compare(5, 1, "\n") == 0) {
        damaged.insert(5, "\r");
    }
    require(parseQuestions(decryptBank(damaged, sampleBankPassword)).size() == 12, "BANK1 CRLF");
}

void testResults()
{
    const std::string filename = u8"Проверка результатов.tsv";
    Files::write(filename, "");
    Files::appendResult(filename, "first\tbank", 4, 3);
    Files::appendResult(filename, "second\nbank", 2, 1);
    std::istringstream rows(Files::read(filename));
    _wremove(L"Проверка результатов.tsv");

    std::string row;
    require(static_cast<bool>(std::getline(rows, row)) && row.substr(20) == "\tfirst bank\t4\t3",
        "first TSV row");
    require(static_cast<bool>(std::getline(rows, row)) && row.substr(20) == "\tsecond bank\t2\t1",
        "second TSV row");
    require(!std::getline(rows, row), "unexpected extra TSV entry");
}
}

int wmain(int argc, wchar_t** argv)
{
    if (argc != 3) {
        return 2;
    }
    try {
        const std::string plaintext = readFixture(argv[1]);
        testHashTable();
        testTypedKeysAndGrowth();
        testDemo();
        testInputAndTheory();
        testParser();
        testQuiz(plaintext);
        testBank(plaintext, readFixture(argv[2]));
        testResults();
        std::cout << "Course core tests passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
