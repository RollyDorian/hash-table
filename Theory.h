#pragma once

#include <cstddef>
#include <string>
#include <vector>

struct TheoryPage {
    std::string topic;
    std::string title;
    std::string filename;
};

// Хранит порядок страниц и первую страницу каждого раздела из оглавления TSV.
class Theory {
public:
    explicit Theory(const std::string& contents);

    std::size_t pageCount() const;
    const TheoryPage& page(std::size_t index) const;
    const std::vector<std::size_t>& sectionStarts() const;
    std::size_t firstPage(const std::string& topic) const;
    std::size_t pageForFile(const std::string& filename) const;

private:
    std::vector<TheoryPage> pages_;
    std::vector<std::size_t> sectionStarts_;
};
