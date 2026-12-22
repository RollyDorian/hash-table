#include "Theory.h"

#include <set>
#include <sstream>
#include <stdexcept>

Theory::Theory(const std::string& contents)
{
    const std::size_t beginning = contents.compare(0, 3, "\xef\xbb\xbf") == 0 ? 3 : 0;
    std::istringstream input(contents.substr(beginning));
    std::set<std::string> filenames;
    std::set<std::string> topics;
    std::string line;
    std::size_t row = 0;
    while (std::getline(input, line)) {
        ++row;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.find_first_not_of(" \t") == std::string::npos) {
            continue;
        }

        TheoryPage page;
        std::istringstream fields(line);
        std::getline(fields, page.topic, '\t');
        std::getline(fields, page.title, '\t');
        std::getline(fields, page.filename);
        if (page.topic.find_first_of(" ") != std::string::npos
            || page.topic.empty() || page.title.find_first_not_of(' ') == std::string::npos
            || page.filename.find_first_not_of(' ') == std::string::npos
            || page.filename.front() == '/' || page.filename.find_first_of("\t:\\") != std::string::npos
            || page.filename == "." || page.filename == ".."
            || !filenames.insert(page.filename).second) {
            throw std::runtime_error(u8"Некорректная строка оглавления: " + std::to_string(row));
        }

        if (pages_.empty() || page.topic != pages_.back().topic) {
            if (!topics.insert(page.topic).second) {
                throw std::runtime_error(u8"Страницы раздела должны идти подряд: " + page.topic);
            }
            sectionStarts_.push_back(pages_.size());
        }
        pages_.push_back(page);
    }
    if (pages_.empty()) {
        throw std::runtime_error(u8"В оглавлении нет страниц.");
    }
}

std::size_t Theory::pageCount() const
{
    return pages_.size();
}

const TheoryPage& Theory::page(std::size_t index) const
{
    return pages_.at(index);
}

const std::vector<std::size_t>& Theory::sectionStarts() const
{
    return sectionStarts_;
}

std::size_t Theory::firstPage(const std::string& topic) const
{
    for (const std::size_t index : sectionStarts_) {
        if (pages_[index].topic == topic) {
            return index;
        }
    }
    return pages_.size();
}

std::size_t Theory::pageForFile(const std::string& filename) const
{
    for (std::size_t index = 0; index < pages_.size(); ++index) {
        if (pages_[index].filename == filename) {
            return index;
        }
    }
    return pages_.size();
}
