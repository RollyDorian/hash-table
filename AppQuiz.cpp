#include "App.h"

#include "AppSettings.h"
#include "Bank.h"
#include "FileUtils.h"
#include "Input.h"

#include <FL/Fl.H>
#include <FL/Fl_Native_File_Chooser.H>
#include <FL/fl_ask.H>

#include <cmath>
#include <initializer_list>
#include <stdexcept>
#include <utility>

namespace {
constexpr char bankFilter[] = u8"Банк вопросов\t*.bank";
constexpr char textFilter[] = u8"Текстовый банк\t*.txt";

std::string chooseFile(const char* filter, bool save)
{
    Fl_Native_File_Chooser dialog;
    if (save) {
        dialog.type(Fl_Native_File_Chooser::BROWSE_SAVE_FILE);
        dialog.options(Fl_Native_File_Chooser::SAVEAS_CONFIRM | Fl_Native_File_Chooser::USE_FILTER_EXT);
    }
    dialog.filter(filter);
    const int result = dialog.show();
    if (result < 0) {
        throw std::runtime_error(dialog.errmsg());
    }
    if (result == 0) {
        return dialog.filename();
    }
    return {};
}
}

void App::handleQuiz(Fl_Widget* widget)
{
    if (widget == ui_.submit) {
        submit();
    } else if (widget == ui_.hint && quiz_.canUseTheory()) {
        const std::string& hint = quiz_.currentQuestion().hint;
        if (hint.empty()) {
            fl_message("%s", u8"Откройте связанный раздел кнопкой «Материал».");
        } else {
            fl_message("%s", hint.c_str());
        }
    } else if (widget == ui_.quizTheory && quiz_.canUseTheory()) {
        for (const std::string& topic : quiz_.currentQuestion().topics) {
            if (theory_.firstPage(topic) < theory_.pageCount()) {
                showTopic(topic);
                return;
            }
        }
        throw std::runtime_error(u8"В каталоге нет темы этого вопроса.");
    } else if (!quiz_.active()) {
        if (widget == ui_.loadBank) {
            loadBank();
        } else if (widget == ui_.encrypt || widget == ui_.decrypt) {
            convertBank(widget == ui_.encrypt);
        } else if (widget == ui_.startTest) {
            beginTest();
        }
    }
}

void App::loadDefaultBank()
{
    try {
        bank_ = parseQuestions(decryptBank(Files::read(dataDirectory_ + "questions.bank"), sampleBankPassword));
        bankName_ = u8"Учебный банк";
        ui_.question->value(u8"Настройте тест и нажмите «Начать».");
    } catch (const std::exception& error) {
        ui_.question->value(error.what());
        ui_.feedback->copy_label(u8"Подключите другой банк через кнопку «Открыть банк…».");
        bankName_ = u8"Банк не загружен";
    }
    ui_.bankName->copy_label(bankName_.c_str());
}

void App::loadBank()
{
    const std::string path = chooseFile(bankFilter, false);
    if (path.empty()) {
        return;
    }
    const char* password = fl_password("%s", "", u8"Пароль банка вопросов");
    if (!password) {
        return;
    }

    // Действующий банк меняется после успешной расшифровки и проверки вопросов.
    std::vector<Question> loaded = parseQuestions(decryptBank(Files::read(path), password));
    std::string name = path.substr(path.find_last_of("/\\") + 1);
    bank_.swap(loaded);
    bankName_.swap(name);
    ui_.bankName->copy_label(bankName_.c_str());
    ui_.question->value(u8"Банк загружен. Настройте тест и нажмите «Начать».");
    ui_.feedback->copy_label("");
    updateQuizControls();
}

void App::convertBank(bool encrypt)
{
    const std::string source = chooseFile(encrypt ? textFilter : bankFilter, false);
    if (source.empty()) {
        return;
    }
    const char* password = fl_password("%s", "", u8"Пароль банка вопросов");
    if (!password) {
        return;
    }

    const std::string contents = Files::read(source);
    std::string result;
    if (encrypt) {
        parseQuestions(contents);
        result = encryptBank(contents, password);
    } else {
        result = decryptBank(contents, password);
    }
    const std::string destination = chooseFile(encrypt ? bankFilter : textFilter, true);
    if (!destination.empty()) {
        Files::write(destination, result);
        fl_message("%s", u8"Файл сохранён.");
    }
}

void App::beginTest()
{
    const int count = parseInteger(ui_.count->value(), 1, AppSettings::maximumQuestionCount);
    const int minutes = parseInteger(ui_.minutes->value(), 0, AppSettings::maximumMinutes);
    std::vector<Question> selected = selectQuestions(bank_, ui_.filter->value(),
        ui_.difficulty->value() + 1, static_cast<std::size_t>(count));
    if (selected.empty()) {
        throw std::runtime_error(u8"Нет вопросов с такими настройками.");
    }

    const std::size_t available = selected.size();
    quiz_.start(std::move(selected), ui_.mode->value() == 1);
    ui_.feedback->copy_label("");
    if (available < static_cast<std::size_t>(count)) {
        const std::string message = u8"Подходящих вопросов: " + std::to_string(available) + '.';
        ui_.feedback->copy_label(message.c_str());
    }
    if (quiz_.isControl()) {
        ui_.helpWindow->hide();
        ui_.tabs->value(ui_.quizTab);
    }

    Fl::remove_timeout(onTimer, this);
    timedTest_ = minutes > 0;
    deadline_ = std::chrono::steady_clock::now() + std::chrono::minutes(minutes);
    renderQuestion();
    if (timedTest_) {
        Fl::add_timeout(1.0, onTimer, this);
    }
}

void App::renderQuestion()
{
    const Question& question = quiz_.currentQuestion();
    ui_.question->value(question.text.c_str());
    ui_.answer->value("");
    ui_.options->clear();
    if (question.type == QuestionType::Open) {
        ui_.options->hide();
        ui_.answer->show();
        ui_.answer->take_focus();
    } else {
        ui_.answer->hide();
        for (const std::string& option : question.options) {
            ui_.options->add(option.c_str());
        }
        ui_.options->show();
    }
    updateQuizControls();
    updateProgress();
}

void App::submit()
{
    if (!quiz_.active()) {
        return;
    }
    if (timedTest_ && secondsLeft() == 0) {
        finishTest(true);
        return;
    }

    std::vector<int> selected;
    for (int index = 1; index <= ui_.options->nitems(); ++index) {
        if (ui_.options->checked(index)) {
            selected.push_back(index);
        }
    }
    const AnswerStatus answer = quiz_.submit(ui_.answer->value(), selected);
    if (answer == AnswerStatus::Empty) {
        fl_message("%s", u8"Введите ответ или отметьте варианты.");
        return;
    }
    if (!quiz_.isControl()) {
        if (answer == AnswerStatus::Correct) {
            ui_.feedback->copy_label(u8"Верно.");
        } else {
            ui_.feedback->copy_label(u8"Ответ неверный.");
        }
    } else {
        ui_.feedback->copy_label("");
    }

    if (quiz_.active()) {
        renderQuestion();
    } else {
        finishTest(false);
    }
}

void App::finishTest(bool timedOut)
{
    quiz_.finish();
    Fl::remove_timeout(onTimer, this);
    timedTest_ = false;
    ui_.answer->hide();
    ui_.options->hide();
    std::string summary = u8"Верных ответов: " + std::to_string(quiz_.correctCount())
        + " / " + std::to_string(quiz_.totalCount());
    if (timedOut) {
        const std::size_t unanswered = quiz_.totalCount() - quiz_.answeredCount();
        summary += u8"\nВремя вышло. Без ответа: " + std::to_string(unanswered);
    }
    ui_.question->value(summary.c_str());
    ui_.progress->copy_label("");
    updateQuizControls();
    Files::appendResult(Files::resultsPath(), bankName_, quiz_.totalCount(), quiz_.correctCount());
    ui_.feedback->copy_label(u8"Результат сохранён.");
}

int App::secondsLeft() const
{
    const std::chrono::duration<double> remaining = deadline_ - std::chrono::steady_clock::now();
    if (remaining.count() <= 0.0) {
        return 0;
    }
    return static_cast<int>(std::ceil(remaining.count()));
}

void App::updateProgress()
{
    std::string text = u8"Вопрос " + std::to_string(quiz_.answeredCount() + 1)
        + " / " + std::to_string(quiz_.totalCount());
    if (timedTest_) {
        const int seconds = secondsLeft();
        text += u8"    Осталось " + std::to_string(seconds / 60) + ':';
        if (seconds % 60 < 10) {
            text += '0';
        }
        text += std::to_string(seconds % 60);
    }
    ui_.progress->copy_label(text.c_str());
}

void App::updateQuizControls()
{
    const bool active = quiz_.active();
    const std::initializer_list<Fl_Widget*> inputs{
        ui_.loadBank, ui_.encrypt, ui_.decrypt, ui_.count, ui_.difficulty, ui_.filter, ui_.minutes, ui_.mode
    };
    for (Fl_Widget* input : inputs) {
        setEnabled(input, !active);
    }
    setEnabled(ui_.startTest, !active && !bank_.empty());
    setEnabled(ui_.submit, active);
    setEnabled(ui_.hint, quiz_.canUseTheory());
    setEnabled(ui_.quizTheory, quiz_.canUseTheory());

    const bool control = active && quiz_.isControl();
    setEnabled(ui_.help, !control);
    setEnabled(ui_.theoryTab, !control);
    setEnabled(ui_.demoTab, !control);
}

void App::onTimer(void* context)
{
    App* app = static_cast<App*>(context);
    if (!app->quiz_.active() || !app->timedTest_) {
        return;
    }

    // FLTK будит интерфейс каждую секунду. Время определяется по общему сроку, без накопления задержки.
    try {
        if (app->secondsLeft() == 0) {
            app->finishTest(true);
        } else {
            app->updateProgress();
            Fl::repeat_timeout(1.0, onTimer, context);
        }
    } catch (const std::exception& error) {
        fl_alert("%s", error.what());
    }
}
