#include "Bank.h"

#include <windows.h>
#include <bcrypt.h>
#include <wincrypt.h>

#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {
constexpr char version[] = "BANK1";
constexpr std::size_t versionSize = sizeof(version) - 1;
constexpr ULONG saltSize = 16;
constexpr ULONG nonceSize = 12;
constexpr ULONG tagSize = 16;
constexpr ULONG keySize = 32;
constexpr ULONGLONG iterations = 200000;
constexpr std::size_t headerSize = versionSize + saltSize + nonceSize + tagSize;
using Bytes = std::vector<unsigned char>;

struct Algorithm {
    BCRYPT_ALG_HANDLE handle = nullptr;

    ~Algorithm()
    {
        if (handle) {
            BCryptCloseAlgorithmProvider(handle, 0);
        }
    }
};

struct Key {
    BCRYPT_KEY_HANDLE handle = nullptr;

    ~Key()
    {
        if (handle) {
            BCryptDestroyKey(handle);
        }
    }
};

struct KeyBytes {
    std::array<unsigned char, keySize> bytes{};

    ~KeyBytes()
    {
        SecureZeroMemory(bytes.data(), bytes.size());
    }
};

struct BankData {
    std::array<unsigned char, saltSize> salt{};
    std::array<unsigned char, nonceSize> nonce{};
    std::array<unsigned char, tagSize> tag{};
    Bytes ciphertext;
};

ULONG checkedSize(std::size_t size)
{
    if (size > (std::numeric_limits<ULONG>::max)()) {
        throw std::runtime_error(u8"Файл банка или пароль слишком длинный.");
    }
    return static_cast<ULONG>(size);
}

void check(NTSTATUS status, const char* error)
{
    if (status < 0) {
        throw std::runtime_error(error);
    }
}

void openAesKey(Algorithm& aes, Key& key, BankData& bank, const std::string& password)
{
    Algorithm sha;
    check(BCryptOpenAlgorithmProvider(&sha.handle, BCRYPT_SHA256_ALGORITHM, nullptr,
        BCRYPT_ALG_HANDLE_HMAC_FLAG), u8"Не удалось открыть алгоритм вывода ключа.");

    KeyBytes material;
    auto* passwordBytes = reinterpret_cast<PUCHAR>(const_cast<char*>(password.data()));
    check(BCryptDeriveKeyPBKDF2(sha.handle, passwordBytes, checkedSize(password.size()),
        bank.salt.data(), saltSize, iterations, material.bytes.data(), keySize, 0),
        u8"Не удалось получить ключ из пароля.");

    check(BCryptOpenAlgorithmProvider(&aes.handle, BCRYPT_AES_ALGORITHM, nullptr, 0),
        u8"Не удалось открыть AES.");
    wchar_t mode[] = BCRYPT_CHAIN_MODE_GCM;
    check(BCryptSetProperty(aes.handle, BCRYPT_CHAINING_MODE, reinterpret_cast<PUCHAR>(mode),
        sizeof(mode), 0), u8"Не удалось настроить режим GCM.");
    check(BCryptGenerateSymmetricKey(aes.handle, &key.handle, nullptr, 0,
        material.bytes.data(), keySize, 0), u8"Не удалось создать ключ банка.");
}

void fillRandom(unsigned char* bytes, ULONG size)
{
    check(BCryptGenRandom(nullptr, bytes, size, BCRYPT_USE_SYSTEM_PREFERRED_RNG),
        u8"Не удалось получить случайные данные для банка.");
}

std::string toBase64(const Bytes& data)
{
    DWORD size = 0;
    const DWORD options = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
    if (!CryptBinaryToStringA(data.data(), checkedSize(data.size()), options, nullptr, &size)) {
        throw std::runtime_error(u8"Не удалось подготовить кодирование банка.");
    }

    std::string text(size, '\0');
    if (!CryptBinaryToStringA(data.data(), checkedSize(data.size()), options, &text[0], &size)) {
        throw std::runtime_error(u8"Не удалось закодировать банк.");
    }
    text.resize(size);
    return text;
}

Bytes fromBase64(const std::string& text)
{
    if (text.empty() || text.find('\0') != std::string::npos) {
        throw std::runtime_error(u8"Нет зашифрованных данных банка.");
    }
    DWORD size = 0;
    const DWORD options = CRYPT_STRING_BASE64 | CRYPT_STRING_STRICT;
    if (!CryptStringToBinaryA(text.data(), checkedSize(text.size()), options, nullptr, &size, nullptr, nullptr)) {
        throw std::runtime_error(u8"Неверное кодирование Base64 в банке.");
    }

    Bytes data(size);
    if (!CryptStringToBinaryA(text.data(), checkedSize(text.size()), options, data.data(), &size, nullptr, nullptr)) {
        throw std::runtime_error(u8"Не удалось декодировать банк.");
    }
    data.resize(size);
    return data;
}

std::string encodeBank(const BankData& bank)
{
    // BANK1 сохраняет порядок байтов старых банков: версия, соль, nonce, тег, шифротекст.
    Bytes data(version, version + versionSize);
    data.insert(data.end(), bank.salt.begin(), bank.salt.end());
    data.insert(data.end(), bank.nonce.begin(), bank.nonce.end());
    data.insert(data.end(), bank.tag.begin(), bank.tag.end());
    data.insert(data.end(), bank.ciphertext.begin(), bank.ciphertext.end());
    return std::string(version) + '\n' + toBase64(data);
}

BankData decodeBank(const std::string& envelope)
{
    const std::size_t lineEnd = envelope.find('\n');
    if (lineEnd == std::string::npos) {
        throw std::runtime_error(u8"Отсутствует заголовок BANK1.");
    }
    std::string heading = envelope.substr(0, lineEnd);
    if (!heading.empty() && heading.back() == '\r') {
        heading.pop_back();
    }
    if (heading != version) {
        throw std::runtime_error(u8"Ожидался файл банка формата BANK1.");
    }
    const Bytes data = fromBase64(envelope.substr(lineEnd + 1));
    if (data.size() < headerSize || !std::equal(data.begin(), data.begin() + versionSize, version)) {
        throw std::runtime_error(u8"Заголовок зашифрованного банка повреждён.");
    }

    BankData result;
    auto current = data.begin() + versionSize;
    std::copy_n(current, saltSize, result.salt.begin());
    current += saltSize;
    std::copy_n(current, nonceSize, result.nonce.begin());
    current += nonceSize;
    std::copy_n(current, tagSize, result.tag.begin());
    current += tagSize;
    result.ciphertext.assign(current, data.end());
    return result;
}

BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO authInfo(BankData& bank)
{
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce = bank.nonce.data();
    info.cbNonce = nonceSize;
    info.pbTag = bank.tag.data();
    info.cbTag = tagSize;
    return info;
}
}

std::string encryptBank(const std::string& plaintext, const std::string& password)
{
    const ULONG size = checkedSize(plaintext.size());
    BankData bank;
    fillRandom(bank.salt.data(), saltSize);
    fillRandom(bank.nonce.data(), nonceSize);

    Algorithm aes;
    Key key;
    openAesKey(aes, key, bank, password);

    auto info = authInfo(bank);
    auto* input = reinterpret_cast<PUCHAR>(const_cast<char*>(plaintext.data()));
    bank.ciphertext.resize(size == 0 ? 1 : size);
    ULONG written = 0;
    check(BCryptEncrypt(key.handle, input, size, &info, nullptr, 0,
        bank.ciphertext.data(), size, &written, 0), u8"Не удалось зашифровать банк.");
    bank.ciphertext.resize(written);
    return encodeBank(bank);
}

std::string decryptBank(const std::string& envelope, const std::string& password)
{
    BankData bank = decodeBank(envelope);
    const ULONG size = checkedSize(bank.ciphertext.size());
    Algorithm aes;
    Key key;
    openAesKey(aes, key, bank, password);

    auto info = authInfo(bank);
    unsigned char empty = 0;
    unsigned char* input = size == 0 ? &empty : bank.ciphertext.data();
    Bytes plaintext(size == 0 ? 1 : size);
    ULONG written = 0;
    check(BCryptDecrypt(key.handle, input, size, &info, nullptr, 0,
        plaintext.data(), size, &written, 0), u8"Неверный пароль или файл банка повреждён.");
    return std::string(plaintext.begin(), plaintext.begin() + written);
}
