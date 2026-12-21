#include "Bank.h"
#include "CourseUI.h"
#include "DemoSession.h"
#include "Quiz.h"

#include <FL/Fl.H>
#include <FL/Fl_Native_File_Chooser.H>
#include <FL/filename.H>
#include <FL/fl_ask.H>
#include <windows.h>

#include <cerrno>
#include <climits>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iterator>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {
std::wstring wide(const std::string& value)
{
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.c_str(), -1, nullptr, 0);
    if (!size) throw std::runtime_error(u8"Некорректный путь к файлу.");
    std::wstring result(size, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.c_str(), -1, &result[0], size);
    result.pop_back();
    return result;
}

std::string utf8(const std::wstring& value)
{
    const int size = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (!size) throw std::runtime_error(u8"Некорректный путь к файлу.");
    std::string result(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, &result[0], size, nullptr, nullptr);
    result.pop_back();
    return result;
}

std::string dataDirectory()
{
    std::wstring path(32768, L'\0');
    const auto length = GetModuleFileNameW(nullptr, &path[0], static_cast<DWORD>(path.size()));
    if (!length || length >= path.size()) throw std::runtime_error(u8"Не удалось определить путь программы.");
    path.resize(length);
    return utf8(path.substr(0, path.find_last_of(L"\\/") + 1)) + "data/";
}

std::string readFile(const std::string& path)
{
    std::ifstream input(wide(path).c_str(), std::ios::binary);
    if (!input) throw std::runtime_error(u8"Не удалось открыть файл: " + path);
    std::ostringstream content;
    content << input.rdbuf();
    if (input.bad()) throw std::runtime_error(u8"Не удалось прочитать файл: " + path);
    return content.str();
}

void writeFile(const std::string& path, const std::string& content, bool append = false)
{
    std::ofstream output(wide(path).c_str(), std::ios::binary | (append ? std::ios::app : std::ios::trunc));
    output << content;
    output.close();
    if (!output) throw std::runtime_error(u8"Не удалось записать файл: " + path);
}

int integer(const char* text, int minValue, int maxValue)
{
    char* end = nullptr;
    errno = 0;
    const auto value = std::strtol(text, &end, 10);
    if (end == text || *end != '\0' || errno == ERANGE || value < minValue || value > maxValue)
        throw std::runtime_error(u8"Введите целое число в допустимом диапазоне.");
    return static_cast<int>(value);
}

std::string chooseFile(const char* filter, bool save)
{
    Fl_Native_File_Chooser dialog(save ? Fl_Native_File_Chooser::BROWSE_SAVE_FILE
                                      : Fl_Native_File_Chooser::BROWSE_FILE);
    dialog.filter(filter);
    if (save) dialog.options(Fl_Native_File_Chooser::SAVEAS_CONFIRM | Fl_Native_File_Chooser::USE_FILTER_EXT);
    const int result = dialog.show();
    if (result < 0) throw std::runtime_error(dialog.errmsg());
    return result == 0 ? dialog.filename() : "";
}

void enabled(Fl_Widget* widget, bool value)
{
    if (value) widget->activate();
    else widget->deactivate();
}

struct Page {
    std::string topic;
    std::string title;
    std::string path;
};

std::vector<Page> loadPages(const std::string& directory)
{
    std::istringstream input(readFile(directory + "contents.tsv"));
    std::vector<Page> pages;
    std::string line;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        Page page;
        std::istringstream row(line);
        std::getline(row, page.topic, '\t');
        std::getline(row, page.title, '\t');
        std::getline(row, page.path);
        if (page.topic.empty() || page.title.empty() || page.path.empty())
            throw std::runtime_error(u8"Ошибка в оглавлении теории.");
        pages.push_back(std::move(page));
    }
    if (pages.empty()) throw std::runtime_error(u8"В оглавлении нет страниц.");
    return pages;
}

class App {
public:
    App();
    ~App() { Fl::remove_timeout(tick, this); }
    int run() { ui_.window->show(); return Fl::run(); }

private:
    void bind(Fl_Widget* widget);
    void dispatch(Fl_Widget* widget);
    void renderDemo();
    void showPage(std::size_t index);
    void showContents();
    void showTopic(const std::string& id);
    void showHelp();
    void loadBank();
    void convertBank(bool encrypt);
    void beginTest();
    void renderQuestion();
    void submit();
    void finishTest();
    void saveResult() const;
    void updateProgress();
    void updateQuizControls();
    static void tick(void* self);

    CourseUI ui_;
    DemoSession demo_{5};
    std::string data_ = dataDirectory();
    std::string theory_ = data_ + "theory/";
    std::vector<Page> pages_ = loadPages(theory_);
    std::vector<std::size_t> sections_;
    std::size_t page_ = 0;
    std::vector<Question> bank_;
    std::string bankName_;
    std::vector<Question> test_;
    std::size_t question_ = 0;
    std::size_t right_ = 0;
    int seconds_ = 0;
    bool active_ = false;
    bool control_ = false;
    bool timed_ = false;
};

App::App()
{
    for (auto* widget : std::initializer_list<Fl_Widget*>{
        ui_.tabs, ui_.topics, ui_.prevPage, ui_.nextPage, ui_.section, ui_.contents, ui_.glossary,
        ui_.insert, ui_.search, ui_.remove, ui_.restart, ui_.previous, ui_.next, ui_.finish,
        ui_.demoTheory, ui_.help, ui_.about, ui_.loadBank, ui_.encrypt, ui_.decrypt, ui_.startTest,
        ui_.hint, ui_.quizTheory, ui_.submit}) bind(widget);

    for (std::size_t i = 0; i < pages_.size(); ++i) {
        if (i == 0 || pages_[i].topic != pages_[i - 1].topic) {
            sections_.push_back(i);
            ui_.topics->add(pages_[i].title.c_str());
        }
    }
    ui_.difficulty->value(2);
    ui_.mode->value(0);
    ui_.count->value("8");
    ui_.minutes->value("0");
    ui_.key->tooltip(u8"Допускаются отрицательные и положительные целые числа.");
    ui_.filter->tooltip(u8"Идентификаторы разделов через запятую. Пустое поле включает все темы.");
    ui_.minutes->tooltip(u8"0 — без ограничения времени.");
    ui_.answer->hide();
    ui_.options->hide();
    ui_.question->value(u8"Выберите банк вопросов и нажмите «Начать».");
    bank_ = parseQuestions(decryptBank(readFile(data_ + "questions.bank"), "course"));
    bankName_ = u8"Учебный банк";
    ui_.bankName->copy_label(bankName_.c_str());
    showContents();
    renderDemo();
    updateQuizControls();
}

void App::bind(Fl_Widget* widget)
{
    widget->callback([](Fl_Widget* clicked, void* context) {
        try {
            static_cast<App*>(context)->dispatch(clicked);
        } catch (const std::exception& error) {
            fl_alert("%s", error.what());
        }
    }, this);
}

void App::dispatch(Fl_Widget* widget)
{
    if (widget == ui_.tabs) {
        if (active_ && control_) ui_.tabs->value(ui_.quizTab);
        return;
    }
    if (widget == ui_.topics) {
        const auto row = ui_.topics->value();
        if (row > 0) showPage(sections_.at(static_cast<std::size_t>(row - 1)));
    } else if (widget == ui_.prevPage && page_ > 0) showPage(page_ - 1);
    else if (widget == ui_.nextPage && page_ + 1 < pages_.size()) showPage(page_ + 1);
    else if (widget == ui_.section) showTopic(pages_[page_].topic);
    else if (widget == ui_.contents) showContents();
    else if (widget == ui_.glossary) ui_.article->load((theory_ + "glossary.html").c_str());
    else if (widget == ui_.demoTheory) showTopic(pages_.back().topic);
    else if (widget == ui_.help) showHelp();
    else if (widget == ui_.about)
        fl_message("%s", u8"Хеш-таблица (цепочки переполнения)\nУчебно-демонстрационная программа\nКурсовой проект по структурам данных");
    else if (widget == ui_.loadBank) loadBank();
    else if (widget == ui_.encrypt || widget == ui_.decrypt) convertBank(widget == ui_.encrypt);
    else if (widget == ui_.startTest) beginTest();
    else if (widget == ui_.submit) submit();
    else if (widget == ui_.hint && active_ && !control_) {
        const auto& hint = test_[question_].hint;
        fl_message("%s", hint.empty() ? u8"Для этого вопроса доступен связанный раздел теории." : hint.c_str());
    } else if (widget == ui_.quizTheory && active_ && !control_) showTopic(test_[question_].topics.front());
    else {
        if (widget == ui_.next) demo_.next();
        else if (widget == ui_.previous) demo_.previous();
        else if (widget == ui_.restart) demo_.restart();
        else if (widget == ui_.finish) demo_.finish();
        else if (widget == ui_.insert || widget == ui_.search || widget == ui_.remove) {
            const auto operation = widget == ui_.insert ? Operation::Insert
                : widget == ui_.search ? Operation::Search : Operation::Remove;
            demo_.start(operation, integer(ui_.key->value(), INT_MIN, INT_MAX));
        }
        renderDemo();
    }
}

void App::showPage(std::size_t index)
{
    page_ = index;
    const auto path = theory_ + pages_[index].path;
    if (ui_.article->load(path.c_str()) != 0) throw std::runtime_error(u8"Страница недоступна: " + path);
    for (std::size_t i = 0; i < sections_.size(); ++i) {
        if (pages_[sections_[i]].topic == pages_[page_].topic)
            ui_.topics->value(static_cast<int>(i + 1));
    }
    enabled(ui_.prevPage, page_ > 0);
    enabled(ui_.nextPage, page_ + 1 < pages_.size());
    enabled(ui_.section, true);
}

void App::showContents()
{
    ui_.article->value(u8"<html><body><h1>Хеш-таблица</h1><p>Выберите раздел в оглавлении слева.</p>"
        u8"<p>Затем откройте демонстрацию и проверьте свои знания в тесте.</p></body></html>");
    ui_.topics->value(0);
    enabled(ui_.prevPage, false);
    enabled(ui_.nextPage, false);
    enabled(ui_.section, false);
}

void App::showTopic(const std::string& id)
{
    for (const auto index : sections_) {
        if (pages_[index].topic == id) {
            showPage(index);
            enabled(ui_.section, true);
            ui_.tabs->value(ui_.theoryTab);
            return;
        }
    }
    throw std::runtime_error(u8"Тема отсутствует в оглавлении: " + id);
}

void App::showHelp()
{
    ui_.helpArticle->load((theory_ + "help.html").c_str());
    ui_.helpWindow->show();
}

void App::renderDemo()
{
    const auto& step = demo_.currentStep();
    ui_.table->clear();
    for (std::size_t i = 0; i < step.snapshot.size(); ++i) {
        const bool active = step.highlight.kind != Highlight::Kind::None && step.highlight.bucket == i;
        std::string line = active ? "@b@C4" : "";
        line += "[" + std::to_string(i) + "]    ";
        std::size_t j = 0;
        for (const int key : step.snapshot[i]) {
            if (j != 0) line += u8"  →  ";
            const bool focus = active && step.highlight.kind == Highlight::Kind::Element
                && j == step.highlight.element;
            line += focus ? "[" + std::to_string(key) + "]" : std::to_string(key);
            ++j;
        }
        if (j == 0) line += u8"∅";
        ui_.table->add(line.c_str());
    }
    ui_.description->copy_label(step.explanation.c_str());
    const auto progress = u8"Шаг " + std::to_string(demo_.stepNumber()) + " / " + std::to_string(demo_.stepCount());
    ui_.step->copy_label(progress.c_str());
    for (auto* widget : {ui_.insert, ui_.search, ui_.remove}) enabled(widget, demo_.canStart());
    enabled(ui_.next, demo_.canGoForward());
    enabled(ui_.finish, demo_.canGoForward());
    enabled(ui_.restart, demo_.canGoBack());
    enabled(ui_.previous, demo_.canGoBack());
}

void App::loadBank()
{
    const auto path = chooseFile(u8"Банк вопросов\t*.bank", false);
    if (path.empty()) return;
    const char* password = fl_password("%s", "", u8"Пароль банка вопросов");
    if (!password) return;
    auto loaded = parseQuestions(decryptBank(readFile(path), password));
    bank_ = std::move(loaded);
    bankName_ = path.substr(path.find_last_of("/\\") + 1);
    ui_.bankName->copy_label(bankName_.c_str());
    updateQuizControls();
}

void App::convertBank(bool encrypt)
{
    const char* textFilter = u8"Текстовый банк\t*.txt";
    const char* bankFilter = u8"Банк вопросов\t*.bank";
    const auto source = chooseFile(encrypt ? textFilter : bankFilter, false);
    if (source.empty()) return;
    const char* password = fl_password("%s", "", u8"Пароль банка вопросов");
    if (!password) return;
    const std::string secret(password);
    const auto contents = readFile(source);
    if (encrypt) parseQuestions(contents);
    const auto result = encrypt ? encryptBank(contents, secret) : decryptBank(contents, secret);
    const auto destination = chooseFile(encrypt ? bankFilter : textFilter, true);
    if (!destination.empty()) {
        writeFile(destination, result);
        fl_message("%s", u8"Файл сохранён.");
    }
}

void App::beginTest()
{
    const auto count = integer(ui_.count->value(), 1, 999);
    const auto minutes = integer(ui_.minutes->value(), 0, 180);
    auto selected = selectQuestions(bank_, ui_.filter->value(), ui_.difficulty->value() + 1,
        static_cast<std::size_t>(count));
    if (selected.empty()) throw std::runtime_error(u8"Нет вопросов с такими настройками.");
    test_ = std::move(selected);
    question_ = right_ = 0;
    control_ = ui_.mode->value() == 1;
    timed_ = minutes > 0;
    seconds_ = minutes * 60;
    active_ = true;
    ui_.feedback->copy_label("");
    renderQuestion();
    if (timed_) Fl::add_timeout(1.0, tick, this);
}

void App::renderQuestion()
{
    const auto& item = test_[question_];
    ui_.question->value(item.text.c_str());
    ui_.answer->value("");
    ui_.options->clear();
    if (item.type == QuestionType::Open) {
        ui_.options->hide();
        ui_.answer->show();
        ui_.answer->take_focus();
    } else {
        ui_.answer->hide();
        for (const auto& option : item.options) ui_.options->add(option.c_str());
        ui_.options->show();
    }
    updateQuizControls();
    updateProgress();
}

void App::submit()
{
    if (!active_) return;
    const auto& item = test_[question_];
    std::vector<int> selected;
    for (int i = 1; i <= ui_.options->nitems(); ++i) {
        if (ui_.options->checked(i)) selected.push_back(i);
    }
    if (item.type == QuestionType::Open ? std::string(ui_.answer->value()).find_first_not_of(" \t") == std::string::npos
                                       : selected.empty()) {
        fl_message("%s", u8"Введите ответ или отметьте варианты.");
        return;
    }
    const bool correct = isCorrect(item, ui_.answer->value(), selected);
    if (correct) ++right_;
    ++question_;
    ui_.feedback->copy_label(control_ ? "" : (correct ? u8"Верно." : u8"Ответ неверный."));
    if (question_ == test_.size()) finishTest();
    else renderQuestion();
}

void App::finishTest()
{
    if (!active_) return;
    active_ = false;
    Fl::remove_timeout(tick, this);
    ui_.answer->hide();
    ui_.options->hide();
    auto summary = u8"Верных ответов: " + std::to_string(right_) + " / " + std::to_string(test_.size());
    if (question_ < test_.size()) summary += u8"\nВремя вышло. Без ответа: " + std::to_string(test_.size() - question_);
    ui_.question->value(summary.c_str());
    ui_.progress->copy_label("");
    updateQuizControls();
    saveResult();
}

void App::saveResult() const
{
    std::wstring path(32768, L'\0');
    const auto size = GetEnvironmentVariableW(L"LOCALAPPDATA", &path[0], static_cast<DWORD>(path.size()));
    if (!size || size >= path.size()) throw std::runtime_error(u8"Папка результатов недоступна.");
    path.resize(size);
    path += L"\\HashTableCourse";
    if (!CreateDirectoryW(path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        throw std::runtime_error(u8"Не удалось создать папку результатов.");
    const auto now = std::time(nullptr);
    std::tm time{};
    gmtime_s(&time, &now);
    char date[32]{};
    std::strftime(date, sizeof date, "%Y-%m-%dT%H:%M:%SZ", &time);
    auto name = bankName_;
    for (char& ch : name) if (ch == '\t' || ch == '\r' || ch == '\n') ch = ' ';
    writeFile(utf8(path) + "/results.tsv", std::string(date) + '\t' + name + '\t'
        + std::to_string(test_.size()) + '\t' + std::to_string(right_) + '\n', true);
    ui_.feedback->copy_label(u8"Результат сохранён.");
}

void App::updateProgress()
{
    auto text = u8"Вопрос " + std::to_string(question_ + 1) + " / " + std::to_string(test_.size());
    if (timed_) text += u8"    Осталось " + std::to_string(seconds_ / 60) + ':'
        + (seconds_ % 60 < 10 ? "0" : "") + std::to_string(seconds_ % 60);
    ui_.progress->copy_label(text.c_str());
}

void App::updateQuizControls()
{
    for (auto* widget : std::initializer_list<Fl_Widget*>{
        ui_.loadBank, ui_.encrypt, ui_.decrypt, ui_.startTest, ui_.count, ui_.difficulty,
        ui_.filter, ui_.minutes, ui_.mode}) enabled(widget, !active_);
    enabled(ui_.submit, active_);
    enabled(ui_.hint, active_ && !control_);
    enabled(ui_.quizTheory, active_ && !control_);
    enabled(ui_.help, !active_ || !control_);
}

void App::tick(void* context)
{
    auto& app = *static_cast<App*>(context);
    if (!app.active_) return;
    try {
        if (--app.seconds_ <= 0) app.finishTest();
        else {
            app.updateProgress();
            Fl::repeat_timeout(1.0, tick, context);
        }
    } catch (const std::exception& error) {
        fl_alert("%s", error.what());
    }
}
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    Fl::scheme("gtk+");
    try {
        App app;
        return app.run();
    } catch (const std::exception& error) {
        fl_alert("%s", error.what());
        return 1;
    }
}
