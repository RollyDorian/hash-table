#include "App.h"

#include <FL/Fl.H>
#include <FL/fl_ask.H>
#include <exception>

int main()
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
