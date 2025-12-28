#ifndef BIGMATH_HPP
#define BIGMATH_HPP

#include <cstdint>
#include <cstddef>
#include <string>
#include <memory>

//Класс для работы с большими целыми числами
class BigInt
{
public:

    // Создать пустое число с capacity = words
    BigInt(size_t words = 0);

    // Создать из hex строки (throws on error)
    explicit BigInt(const std::string& hexstr);

    // Создать из десятичной строки
    static BigInt fromDec(const std::string& decstr);

    // Создать из uint64_t
    static BigInt fromU64(uint64_t v);

    // Копирование
    BigInt(const BigInt& other);
    BigInt& operator=(const BigInt& other);

    ~BigInt();

    // hex-строка
    std::string toHex() const;

    // преобразование в uint64_t (throws если не помещается)
    uint64_t toU64OrDie() const;

    // -1,0,1 как strcmp
    int cmp(const BigInt& other) const;
    bool operator==(const BigInt& other) const;
    bool operator!=(const BigInt& other) const;

    static BigInt mulNaive(const BigInt& a, const BigInt& b);
    static BigInt modNaive(const BigInt& a, const BigInt& m);
    static BigInt modExp(const BigInt& base, const BigInt& exp, const BigInt& mod);
    static BigInt divmod(const BigInt& a, const BigInt& b, BigInt* remainder);

private:

    // Массив слов
    uint32_t* digits_;

    // Длина массива
    size_t length_;

    // 0 или 1
    int sign_;
};

//Класс контекста Монтгомери
class MontgomeryCtx
{
public:

    // Инициализация контекста
    explicit MontgomeryCtx(const BigInt& mod);
    ~MontgomeryCtx();

    // a_bar = a * R mod N
    BigInt toMont(const BigInt& a) const;

    // a = a_bar * R^{-1} mod N
    BigInt fromMont(const BigInt& a_bar) const;

    // r = a*b*R^{-1} mod N
    BigInt mul(const BigInt& a, const BigInt& b) const;

    // r = base^exp mod N
    BigInt exp(const BigInt& base, const BigInt& exp) const;

private:

    // N
    std::unique_ptr<BigInt> mod_;

    // R
    std::unique_ptr<BigInt> R_;

    // R^{-1} mod N
    std::unique_ptr<BigInt> R_inv_;

    // -N^{-1} mod base
    uint32_t nprime_;
    size_t n_words_;
};
// Добавьте эти методы в класс BigInt:


#endif // BIGMATH_HPP
#pragma once
