#pragma once

#include <string>

constexpr char sampleBankPassword[] = "course";

std::string encryptBank(const std::string& plaintext, const std::string& password);
std::string decryptBank(const std::string& envelope, const std::string& password);
