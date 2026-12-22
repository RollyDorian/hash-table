#include "Bank.h"
#include "Quiz.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>

int wmain(int argc, wchar_t** argv)
{
    if (argc != 3) {
        std::cerr << "Usage: CourseBankTool <questions.txt> <questions.bank>\n";
        return 2;
    }
    try {
        std::ifstream input(argv[1], std::ios::binary);
        if (!input) {
            throw std::runtime_error("Cannot open source bank");
        }
        const std::string plaintext((std::istreambuf_iterator<char>(input)), {});
        parseQuestions(plaintext);
        const std::string encrypted = encryptBank(plaintext, sampleBankPassword);
        if (decryptBank(encrypted, sampleBankPassword) != plaintext) {
            throw std::runtime_error("Bank round-trip failed");
        }
        std::ofstream output(argv[2], std::ios::binary | std::ios::trunc);
        output << encrypted;
        output.close();
        if (!output) {
            throw std::runtime_error("Cannot write encrypted bank");
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
