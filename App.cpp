#include "App.h"

#include "AppSettings.h"
#include "FileUtils.h"
#include "Input.h"

#include <FL/Fl.H>
#include <FL/fl_ask.H>

#include <exception>
#include <initializer_list>
#include <stdexcept>

namespace {
std::string bucketLine(const DemoStep& step, std::size_t bucketIndex)
{
    std::string line;
    const bool highlightBucket = step.highlight.kind != Highlight::Kind::None
        && step.highlight.bucket == bucketIndex;
    if (highlightBucket) {
        line = "@b@C" + std::to_string(AppSettings::activeBucketColor);
    }
    line += "[" + std::to_string(bucketIndex) + "]    ";

    std::size_t position = 0;
    for (const Key& key : step.snapshot[bucketIndex]) {
        if (position > 0) {
            line += AppSettings::chainArrow;
        }
        if (highlightBucket && step.highlight.kind == Highlight::Kind::Element
            && position == step.highlight.element) {
            line += "[" + key.label() + "]";
        } else {
            line += key.label();
        }
        ++position;
    }
    if (position == 0) {
        line += AppSettings::emptyBucket;
    }
    return line;
}
}

void App::setEnabled(Fl_Widget* widget, bool enabled)
{
    if (enabled) {
        widget->activate();
    } else {
        widget->deactivate();
    }
}

App::App()
    : dataDirectory_(Files::dataDirectory()),
      theoryDirectory_(dataDirectory_ + "theory/"),
      theory_(Files::read(theoryDirectory_ + "contents.tsv")),
      demo_(AppSettings::initialBucketCount)
{
    setupCallbacks();
    setupControls();
    loadDefaultBank();
    showContents();
    renderDemo();
    updateQuizControls();
}

App::~App()
{
    Fl::remove_timeout(onTimer, this);
    delete ui_.helpWindow;
    delete ui_.window;
}

int App::run()
{
    ui_.window->show();
    return Fl::run();
}

void App::setupCallbacks()
{
    const std::initializer_list<Fl_Widget*> buttons{
        ui_.tabs, ui_.topics, ui_.article, ui_.prevPage, ui_.nextPage, ui_.section, ui_.contents, ui_.glossary,
        ui_.insert, ui_.search, ui_.remove, ui_.restart, ui_.previous, ui_.next, ui_.finish, ui_.demoTheory,
        ui_.help, ui_.about, ui_.loadBank, ui_.encrypt, ui_.decrypt, ui_.startTest, ui_.hint, ui_.quizTheory,
        ui_.submit
    };
    for (Fl_Widget* widget : buttons) {
        widget->callback(onWidget, this);
    }
}

void App::setupControls()
{
    for (const std::size_t index : theory_.sectionStarts()) {
        ui_.topics->add(theory_.page(index).title.c_str());
    }
    ui_.difficulty->value(AppSettings::initialDifficultyIndex);
    ui_.mode->value(AppSettings::initialModeIndex);
    const std::string count = std::to_string(AppSettings::initialQuestionCount);
    ui_.count->value(count.c_str());
    ui_.minutes->value("0");
    ui_.keyType->value(0);
    ui_.key->tooltip(u8"Введите ключ выбранного типа: 2, 1,25 или слово.");
    ui_.filter->tooltip(u8"Идентификаторы разделов через запятую. Пустое поле включает все темы.");
    ui_.minutes->tooltip(u8"0 — без ограничения времени.");
    ui_.answer->hide();
    ui_.options->hide();
}

// FLTK возвращает контекст, переданный при регистрации кнопки, чтобы вызвать нужный экземпляр App.
void App::onWidget(Fl_Widget* widget, void* context)
{
    App* app = static_cast<App*>(context);
    try {
        app->handleWidget(widget);
    } catch (const std::exception& error) {
        fl_alert("%s", error.what());
    }
}

void App::handleWidget(Fl_Widget* widget)
{
    const bool controlTest = quiz_.active() && quiz_.isControl();
    if (widget == ui_.tabs) {
        if (controlTest) {
            ui_.tabs->value(ui_.quizTab);
        }
    } else if (widget == ui_.help) {
        if (!controlTest) {
            showHelp();
        }
    } else if (widget == ui_.about) {
        fl_message("%s", u8"Хеш-таблица (цепочки переполнения)\n"
            u8"Учебно-демонстрационная программа\nКурсовой проект по структурам данных");
    } else if (!controlTest && (handleTheory(widget) || handleDemo(widget))) {
        return;
    } else {
        handleQuiz(widget);
    }
}

bool App::handleTheory(Fl_Widget* widget)
{
    if (widget == ui_.topics) {
        const int row = ui_.topics->value();
        const auto& sections = theory_.sectionStarts();
        if (row > 0 && static_cast<std::size_t>(row) <= sections.size()) {
            showPage(sections[static_cast<std::size_t>(row - 1)]);
        }
    } else if (widget == ui_.article) {
        updatePageControls(ui_.article->filename());
    } else if (widget == ui_.prevPage) {
        if (hasPage_ && pageIndex_ > 0) {
            showPage(pageIndex_ - 1);
        }
    } else if (widget == ui_.nextPage) {
        if (hasPage_ && pageIndex_ + 1 < theory_.pageCount()) {
            showPage(pageIndex_ + 1);
        }
    } else if (widget == ui_.section) {
        if (hasPage_) {
            showTopic(theory_.page(pageIndex_).topic);
        }
    } else if (widget == ui_.contents) {
        showContents();
    } else if (widget == ui_.glossary) {
        const std::string path = theoryDirectory_ + "glossary.html";
        if (ui_.article->load(path.c_str()) != 0) {
            throw std::runtime_error(u8"Словарь недоступен: " + path);
        }
    } else if (widget == ui_.demoTheory) {
        showTopic(AppSettings::demoTopic);
    } else {
        return false;
    }
    return true;
}

bool App::handleDemo(Fl_Widget* widget)
{
    if (widget == ui_.next) {
        demo_.next();
    } else if (widget == ui_.previous) {
        demo_.previous();
    } else if (widget == ui_.restart) {
        demo_.restart();
    } else if (widget == ui_.finish) {
        demo_.finish();
    } else if (widget == ui_.insert || widget == ui_.search || widget == ui_.remove) {
        if (!demo_.canStart()) {
            return true;
        }
        Operation operation;
        if (widget == ui_.insert) {
            operation = Operation::Insert;
        } else if (widget == ui_.search) {
            operation = Operation::Search;
        } else {
            operation = Operation::Remove;
        }
        const Key key = parseKey(ui_.key->value(), static_cast<KeyType>(ui_.keyType->value()));
        demo_.start(operation, key);
    } else {
        return false;
    }
    renderDemo();
    return true;
}

void App::showPage(std::size_t index)
{
    const std::string path = theoryDirectory_ + theory_.page(index).filename;
    if (ui_.article->load(path.c_str()) != 0) {
        throw std::runtime_error(u8"Страница недоступна: " + path);
    }
    updatePageControls(path.c_str());
}

void App::updatePageControls(const char* filename)
{
    if (filename) {
        const std::string path(filename);
        std::string name = path;
        if (path.compare(0, theoryDirectory_.size(), theoryDirectory_) == 0) {
            name = path.substr(theoryDirectory_.size());
        }
        const std::size_t index = theory_.pageForFile(name);
        if (index < theory_.pageCount()) {
            pageIndex_ = index;
            hasPage_ = true;
        }
    }

    int row = 0;
    const auto& sections = theory_.sectionStarts();
    if (hasPage_) {
        const std::size_t first = theory_.firstPage(theory_.page(pageIndex_).topic);
        for (std::size_t i = 0; i < sections.size(); ++i) {
            if (sections[i] == first) {
                row = static_cast<int>(i + 1);
                break;
            }
        }
    }
    ui_.topics->value(row);
    setEnabled(ui_.prevPage, hasPage_ && pageIndex_ > 0);
    setEnabled(ui_.nextPage, hasPage_ && pageIndex_ + 1 < theory_.pageCount());
    setEnabled(ui_.section, hasPage_);
}

void App::showContents()
{
    ui_.article->value(u8"<html><body><h1>Хеш-таблица</h1><p>Выберите раздел в оглавлении слева.</p>"
        u8"<p>Затем откройте демонстрацию и проверьте знания в тесте.</p></body></html>");
    hasPage_ = false;
    updatePageControls(nullptr);
}

void App::showTopic(const std::string& id)
{
    const std::size_t index = theory_.firstPage(id);
    if (index == theory_.pageCount()) {
        throw std::runtime_error(u8"Тема отсутствует в оглавлении: " + id);
    }
    showPage(index);
    ui_.tabs->value(ui_.theoryTab);
}

void App::showHelp()
{
    const std::string path = theoryDirectory_ + "help.html";
    if (ui_.helpArticle->load(path.c_str()) != 0) {
        throw std::runtime_error(u8"Файл справки недоступен: " + path);
    }
    ui_.helpWindow->show();
}

void App::renderDemo()
{
    const DemoStep& step = demo_.currentStep();
    ui_.table->clear();
    std::size_t keys = 0;
    for (std::size_t index = 0; index < step.snapshot.size(); ++index) {
        const std::string line = bucketLine(step, index);
        ui_.table->add(line.c_str());
        keys += step.snapshot[index].size();
    }
    if (step.highlight.kind != Highlight::Kind::None) {
        ui_.table->middleline(static_cast<int>(step.highlight.bucket + 1));
    }
    const std::string statistics = u8"Корзин: " + std::to_string(step.snapshot.size())
        + u8"    Ключей: " + std::to_string(keys);
    ui_.tableStats->copy_label(statistics.c_str());
    ui_.description->copy_label(step.explanation.c_str());
    const std::string progress = u8"Шаг " + std::to_string(demo_.stepNumber())
        + " / " + std::to_string(demo_.stepCount());
    ui_.step->copy_label(progress.c_str());

    setEnabled(ui_.insert, demo_.canStart());
    setEnabled(ui_.search, demo_.canStart());
    setEnabled(ui_.remove, demo_.canStart());
    setEnabled(ui_.next, demo_.canGoForward());
    setEnabled(ui_.finish, demo_.canGoForward());
    setEnabled(ui_.restart, demo_.canGoBack());
    setEnabled(ui_.previous, demo_.canGoBack());
}
