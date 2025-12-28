#include "dh.hpp"
#include <iostream>

/** * Внешние функции, определенные в bigmath.cpp.
 * Они необходимы для выполнения базовых операций над большими числами (BigInt).
 */
extern BigInt exported_random_in_range(const BigInt& min, const BigInt& max);
extern BigInt exported_internal_sub(const BigInt& a, const BigInt& b);

// --- КОНСТРУКТОР ПАРАМЕТРОВ ---
// Принимает простое число p (модуль) и число g (основание/генератор)
DiffieHellman::Params::Params(std::shared_ptr<BigInt> prime, std::shared_ptr<BigInt> generator)
    : p(std::move(prime)), g(std::move(generator)) {
    bitlen = 2048; // По умолчанию 
}

// --- 1. dh_generate_prime (Генерация параметров) ---
// В этой функции мы задаем общие для обеих сторон числа: p и g.
std::shared_ptr<DiffieHellman::Params> DiffieHellman::Params::generate(size_t bits, bool safe_prime) {
    /** * P_HEX — это Безопасное Простое число (Safe Prime).
     * Использование заранее заданных стандартом RFC чисел гарантирует защиту
     * от специфических атак на дискретное логарифмирование.
     */
    const std::string P_HEX =
        "FFFFFFFFFFFFFFFFC90FDAA22168C234C4C6628B80DC1CD1"
        "29024E088A67CC74020BBEA63B139B22514A08798E3404DD"
        "EF9519B3CD3A431B302B0A6DF25F14374FE1356D6D51C245"
        "E485B576625E7EC6F44C42E9A637ED6B0BFF5CB6F406B7ED"
        "EE386BFB5A899FA5AE9F24117C4B1FE649286651ECE65381"
        "FFFFFFFFFFFFFFFF";


    auto p = std::make_shared<BigInt>(P_HEX);
    // Генератор g обычно выбирается равным 2 или 5 для оптимизации вычислений
    auto g = std::make_shared<BigInt>(BigInt::fromU64(2));

    auto params = std::make_shared<Params>(p, g);
    params->bitlen = 2048;
    return params;
}

// --- ГЕНЕРАЦИЯ ПРИВАТНОГО КЛЮЧА ---
// Создает секретное число x, которое знает ТОЛЬКО владелец ключа.
std::shared_ptr<DiffieHellman::PrivateKey> DiffieHellman::PrivateKey::generate(const Params& params) {
    auto priv = std::make_shared<PrivateKey>();

    // Секретный ключ x должен быть случайным в диапазоне [2, p-2]
    BigInt min_v = BigInt::fromU64(2);
    BigInt max_v = exported_internal_sub(*params.p, min_v);

    // Генерируем случайный BigInt с помощью криптографически стойкого ГСЧ
    priv->x = std::make_shared<BigInt>(exported_random_in_range(min_v, max_v));
    priv->bitlen = params.bitlen;
    return priv;
}

// Конструктор публичного ключа
DiffieHellman::PublicKey::PublicKey(std::shared_ptr<BigInt> val) : Y(std::move(val)) {}

// --- 2. dh_compute_public_key (Вычисление открытого ключа) ---
// Формула: Y = g^x mod p
// Этот ключ можно смело передавать по открытому каналу связи.
std::shared_ptr<DiffieHellman::PublicKey> DiffieHellman::PublicKey::compute(const Params& params, const PrivateKey& priv) {
    // Выполняем быстрое возведение в степень по модулю (Modular Exponentiation)
    auto public_val = std::make_shared<BigInt>(BigInt::modExp(*params.g, *priv.x, *params.p));
    return std::make_shared<PublicKey>(public_val);
}

// --- 3. dh_compute_shared_secret (Вычисление общего секрета) ---
// Формула: SharedSecret = (Public_B)^x_A mod p
// Математика гарантирует, что у обеих сторон получится ОДНО И ТО ЖЕ число.
std::shared_ptr<BigInt> DiffieHellman::computeSharedSecret(const Params& params, const PrivateKey& priv, const PublicKey& other_pub) {
    // Возводим полученный открытый ключ другой стороны в свою секретную степень x
    return std::make_shared<BigInt>(BigInt::modExp(*other_pub.Y, *priv.x, *params.p));
}

// --- ПРЕОБРАЗОВАНИЕ В БАЙТЫ ДЛЯ ШИФРОВАНИЯ ---
// Общий секрет (BigInt) переводится в массив байт для использования в алгоритмах вроде BELT или AES.
bool DiffieHellman::deriveKey(const BigInt& shared_secret, uint8_t* out, size_t out_len) {
    std::string hex = shared_secret.toHex();

    // Дополняем HEX-строку нулями слева до нужного размера (2 символа на 1 байт)
    while (hex.length() < out_len * 2) hex = "0" + hex;

    // Конвертируем HEX-пары обратно в байты (unsigned char)
    for (size_t i = 0; i < out_len; i++) {
        out[i] = (uint8_t)std::stoul(hex.substr(i * 2, 2), nullptr, 16);
    }
    return true;
}

// Преобразование секрета в вектор (для удобного хранения)
std::vector<uint8_t> DiffieHellman::sharedSecretToBytes(const BigInt& shared_secret) {
    std::string hex = shared_secret.toHex();
    if (hex.length() % 2 != 0) hex = "0" + hex; // Выравнивание длины строки

    std::vector<uint8_t> res;
    for (size_t i = 0; i < hex.length(); i += 2) {
        res.push_back((uint8_t)std::stoul(hex.substr(i, 2), nullptr, 16));
    }
    return res;
}

// Вспомогательная функция для получения случайного числа в заданных границах
std::shared_ptr<BigInt> DiffieHellman::randomInRange(const BigInt& min, const BigInt& max) {
    return std::make_shared<BigInt>(exported_random_in_range(min, max));
}

// Функция для отладки и вывода информации в консоль
void DiffieHellman::demoConsole(size_t bits, bool safe_prime, const std::string& a_msg, const std::string& b_msg) {
    std::cout << "--- TEST DEFFI-HELLMAN ---" << std::endl;
}