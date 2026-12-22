#pragma once

#include "CourseUI.h"
#include "DemoSession.h"
#include "Quiz.h"
#include "Theory.h"

#include <chrono>
#include <string>
#include <vector>

// Связывает виджеты FLUID с учебными модулями и обновляет экран после действия.
class App {
public:
    App();
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;
    int run();

private:
    void setupCallbacks();
    void setupControls();
    static void setEnabled(Fl_Widget* widget, bool enabled);
    static void onWidget(Fl_Widget* widget, void* context);
    void handleWidget(Fl_Widget* widget);
    bool handleTheory(Fl_Widget* widget);
    bool handleDemo(Fl_Widget* widget);
    void handleQuiz(Fl_Widget* widget);

    void showPage(std::size_t index);
    void updatePageControls(const char* filename);
    void showContents();
    void showTopic(const std::string& id);
    void showHelp();
    void renderDemo();

    void loadDefaultBank();
    void loadBank();
    void convertBank(bool encrypt);
    void beginTest();
    void renderQuestion();
    void submit();
    void finishTest(bool timedOut);
    void updateProgress();
    void updateQuizControls();
    int secondsLeft() const;
    static void onTimer(void* context);

    const std::string dataDirectory_;
    const std::string theoryDirectory_;
    const Theory theory_;
    DemoSession demo_;
    CourseUI ui_;
    std::size_t pageIndex_ = 0;
    bool hasPage_ = false;

    std::vector<Question> bank_;
    std::string bankName_;
    QuizSession quiz_;
    bool timedTest_ = false;
    std::chrono::steady_clock::time_point deadline_;
};
