#pragma once

#include <string>

std::string encryptBank(const std::string& plaintext, const std::string& password);
std::string decryptBank(const std::string& envelope, const std::string& password);
