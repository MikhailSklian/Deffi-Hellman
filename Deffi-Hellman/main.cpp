#include "dh.hpp"
#include "belt.hpp"
#include <iostream>
#include <vector>
#include <string>
#include <iomanip>
#include <fstream>
#include <stdexcept>
#include <cstdint>
#include <algorithm>
#include <sstream>   



uint64_t readSecretFromUSB(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Cannot open secret file on USB!");
    }
    uint64_t secret = 0;
    file.read(reinterpret_cast<char*>(&secret), sizeof(secret));
    if (!file) throw std::runtime_error("Error reading secret from USB!");
    return secret;
}

struct Participant {
    std::string name;                                  // Имя (для вывода в консоль)
    std::shared_ptr<DiffieHellman::PrivateKey> priv;  // Закрытый ключ (a или b)
    std::shared_ptr<DiffieHellman::PublicKey> pub;    // Открытый ключ (A или B)
    std::shared_ptr<BigInt> shared_secret;            // Вычисленный общий секрет (s)
    std::shared_ptr<BigInt> shared_secret_with_const; // Общий секрет с флешкой
    std::unique_ptr<BeltCipher> belt;                 // Экземпляр шифра BELT для общения

    Participant(const std::string& n) : name(n) {}

    // Генерация пары ключей (закрытый + открытый)
    void generateKeys(const DiffieHellman::Params& params) {
        priv = DiffieHellman::PrivateKey::generate(params);
        pub = DiffieHellman::PublicKey::compute(params, *priv);
    }

    /**
     * Вычисление общего секрета с учетом константы с флешки
     * @param params - параметры DH
     * @param other_pub - публичный ключ другой стороны
     * @param usb_const - 64-битная константа с флешки
     */
    void computeSharedSecret(const DiffieHellman::Params& params,
        const DiffieHellman::PublicKey& other_pub,
        uint64_t usb_const) {
        // Стандартный общий секрет
        shared_secret = DiffieHellman::computeSharedSecret(params, *priv, other_pub);

        // Преобразуем BigInt в массив байт
        std::vector<uint8_t> secret_bytes = DiffieHellman::sharedSecretToBytes(*shared_secret);

        // Проверим, что у нас хотя бы 8 байт
        if (secret_bytes.size() < 8) {
            throw std::runtime_error("Shared secret too small for USB XOR!");
        }

        // Берем последние 8 байт и делаем XOR с usb_const
        uint64_t last8 = 0;
        for (int i = 0; i < 8; ++i) {
            last8 <<= 8;
            last8 |= secret_bytes[secret_bytes.size() - 8 + i];
        }
        last8 ^= usb_const;

        // Записываем обратно в последние 8 байт
        for (int i = 7; i >= 0; --i) {
            secret_bytes[secret_bytes.size() - 8 + i] = last8 & 0xFF;
            last8 >>= 8;
        }

        // Конвертируем массив байт в HEX-строку
        std::string hex;
        for (auto b : secret_bytes) {
            std::stringstream ss;
            ss << std::hex << std::setw(2) << std::setfill('0') << (int)b;
            hex += ss.str();
        }

        // Создаем новый BigInt из HEX
        shared_secret_with_const = std::make_shared<BigInt>(BigInt(hex));

        // Генерация ключа для BELT
        uint8_t key[32] = { 0 };
        DiffieHellman::deriveKey(*shared_secret_with_const, key, 32);
        belt = std::make_unique<BeltCipher>(key);
    }



    /**
     * Шифрование сообщения
     * @param msg - строка для шифрования
     * @return вектор байт с зашифрованным сообщением
     */
    std::vector<uint8_t> encryptMessage(const std::string& msg) {
        if (!belt) throw std::runtime_error("BeltCipher not initialized!");

        // Дополняем строку нулями до кратности 16
        std::string padded_msg = msg;
        size_t padded_size = (padded_msg.size() + 15) / 16 * 16;
        padded_msg.resize(padded_size, '\0');

        std::vector<uint8_t> ciphertext;
        belt->encryptECB(reinterpret_cast<const uint8_t*>(padded_msg.data()),
            padded_msg.size(),
            ciphertext);
        return ciphertext;
    }

    /**
     * Расшифрование сообщения
     * @param ciphertext - зашифрованный вектор байт
     * @return расшифрованная строка
     */
    std::string decryptMessage(const std::vector<uint8_t>& ciphertext) {
        if (!belt) throw std::runtime_error("BeltCipher not initialized!");
        if (ciphertext.empty()) return "";

        std::vector<uint8_t> plaintext;
        belt->decryptECB(ciphertext.data(), ciphertext.size(), plaintext);

        // Конвертация обратно в строку
        return std::string(reinterpret_cast<const char*>(plaintext.data()));
    }
};

int main() {
    try {
        std::cout << "=== Diffie–Hellman Protocol + BELT (Lab 6) ===\n\n";

        // --- ШАГ 1: Подготовка системы ---
        // Генерируем общие параметры p (модуль) и g (основание)
        auto params = DiffieHellman::Params::generate(2048, false);
        std::cout << "System parameters:\n";
        std::cout << "p (modulus): " << params->p->toHex() << "\n";
        std::cout << "g (generator): " << params->g->toHex() << "\n\n";

        // Создаем двух участников
        Participant alice("Алиса"), bob("Боб");

        // --- ШАГ 2: Генерация локальных ключей ---
        // Каждый участник создает свой закрытый ключ и вычисляет открытый
        alice.generateKeys(*params);
        bob.generateKeys(*params);

        // ВЫВОД ЗАКРЫТЫХ И ОТКРЫТЫХ КЛЮЧЕЙ
        std::cout << "Party ALICE:\n";
        std::cout << "  a (private key): " << alice.priv->x->toHex() << "\n";
        std::cout << "  A (public key): " << alice.pub->Y->toHex() << "\n\n";

        std::cout << "Party BOB:\n";
        std::cout << "  b (private key): " << bob.priv->x->toHex() << "\n";
        std::cout << "  B (public key): " << bob.pub->Y->toHex() << "\n\n";

        // --- ШАГ 3: Обмен открытыми ключами и вычисление секрета ---
        uint64_t usb_const = readSecretFromUSB("E:/secret.bin"); // путь к файлу с флешки

        alice.computeSharedSecret(*params, *bob.pub, usb_const);
        bob.computeSharedSecret(*params, *alice.pub, usb_const);

        std::cout << "KEY EXCHANGE RESULT:\n";
        std::cout << "  Secret s (Alice): " << alice.shared_secret_with_const->toHex() << "\n";
        std::cout << "  Secret s (Bob):   " << bob.shared_secret_with_const->toHex() << "\n";

        // Проверка: s должен быть одинаковым у обоих с учетом флешки
        if (*alice.shared_secret_with_const == *bob.shared_secret_with_const) {
            std::cout << "[OK] Secret values MATCH with USB constant!\n\n";
        }
        else {
            std::cout << "[ERR] Error: secret values DO NOT MATCH with USB constant!\n\n";
            return 1;
        }


        // --- ШАГ 4: Защищенное двустороннее общение ---
        std::string text;

        // Часть А: Сообщение от Алисы к Бобу
        std::cout << "1. Message from ALICE to Bob: ";
        std::getline(std::cin, text);
        auto enc_a = alice.encryptMessage(text); // Алиса шифрует общим ключом

        std::cout << "   (BELT ciphertext: ";
        for (auto b : enc_a) std::cout << std::hex << std::setw(2) << std::setfill('0') << (int)b;
        std::cout << std::dec << ")\n";

        // Боб получает байты и расшифровывает их тем же общим ключом
        std::cout << "   Bob decrypted: \"" << bob.decryptMessage(enc_a) << "\"\n\n";

        // Часть Б: Ответ от Боба к Алисе
        std::cout << "2. Reply from BOB to Alice: ";
        std::getline(std::cin, text);
        auto enc_b = bob.encryptMessage(text); // Боб шифрует

        std::cout << "   (BELT ciphertext: ";
        for (auto b : enc_b) std::cout << std::hex << std::setw(2) << std::setfill('0') << (int)b;
        std::cout << std::dec << ")\n";

        // Алиса расшифровывает
        std::cout << "   Alice decrypted: \"" << alice.decryptMessage(enc_b) << "\"\n";

        std::cout << "\n=== Exchange completed successfully ===\n";

    }
    catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
    }

    return 0;
}
