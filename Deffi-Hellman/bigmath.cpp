#include "bigmath.hpp"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <stdexcept>
#include <vector>
#include <algorithm>
#include <memory>
#include <cctype>
#include <limits>
#include <cmath>
#include <cstring>
#include <random>
#include <chrono>

namespace {

    // =========================================================================
    // КОНСТАНТЫ И СТРУКТУРЫ ДЛЯ РАБОТЫ С BIGINT
    // =========================================================================

    // Константы для работы с 32-битными словами
    constexpr size_t   WORD_BITS = 32;                    // Размер слова в битах
    constexpr uint64_t WORD_BASE = 1ULL << WORD_BITS;     // Основание системы (2^32)
    constexpr uint32_t MAX_WORD = 0xFFFFFFFF;             // Максимальное значение слова

    // Структура для доступа к приватным полям BigInt (обход инкапсуляции)
    struct BigIntAccess
    {
        uint32_t* digits_;  // Массив цифр (слов)
        size_t length_;     // Длина массива (количество значимых слов)
        int sign_;          // Знак: 0 - ноль, 1 - положительное
    };

    // Макросы для доступа к приватным полям BigInt
#define GET_ACCESS(a) (*reinterpret_cast<BigIntAccess*>(&a))
#define GET_CONST_ACCESS(a) (*reinterpret_cast<const BigIntAccess*>(const_cast<BigInt*>(&a)))

// =========================================================================
// ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ ДЛЯ BIGINT
// =========================================================================

// Функция нормализации BigInt - удаляет ведущие нули
    void normalize(BigInt& a) {
        BigIntAccess& acc = GET_ACCESS(a);
        // Удаляем нулевые старшие слова
        while (acc.length_ > 0 && acc.digits_[acc.length_ - 1] == 0) {
            acc.length_--;
        }
        // Если все слова нулевые - число равно 0
        if (acc.length_ == 0) {
            acc.sign_ = 0;
        }
    }

    BigInt internal_sub(const BigInt& a, const BigInt& b) {
        const BigIntAccess& acc_a = GET_CONST_ACCESS(a);
        const BigIntAccess& acc_b = GET_CONST_ACCESS(b);

        size_t len = std::max(acc_a.length_, acc_b.length_);
        BigInt result(len);
        BigIntAccess& acc_res = GET_ACCESS(result);
        uint64_t borrow = 0;

        for (size_t i = 0; i < len; ++i) {
            // Берем текущие цифры (0 если вышли за границы)
            uint64_t a_val = (i < acc_a.length_) ? acc_a.digits_[i] : 0;
            uint64_t b_val = (i < acc_b.length_) ? acc_b.digits_[i] : 0;

            // Вычитаем с учетом заема
            int64_t diff = (int64_t)a_val - (int64_t)b_val - borrow;

            if (diff < 0) {
                diff += WORD_BASE;  // Занимаем из старшего разряда
                borrow = 1;
            }
            else {
                borrow = 0;
            }

            acc_res.digits_[i] = (uint32_t)diff;
        }

        acc_res.length_ = len;
        normalize(result);

        // Устанавливаем знак (упрощенно - всегда положительный в нашем случае)
        acc_res.sign_ = 1;
        return result;
    }

    // Внутренняя функция сложения (a + b)
    BigInt internal_add(const BigInt& a, const BigInt& b) {
        const BigIntAccess& acc_a = GET_CONST_ACCESS(a);
        const BigIntAccess& acc_b = GET_CONST_ACCESS(b);

        size_t len = std::max(acc_a.length_, acc_b.length_);
        BigInt result(len + 1);  // +1 для возможного переноса
        BigIntAccess& acc_res = GET_ACCESS(result);
        uint64_t carry = 0;  // Флаг переноса

        // Поразрядное сложение
        for (size_t i = 0; i < len; ++i) {
            uint64_t sum = carry;  // Начинаем с переноса
            if (i < acc_a.length_) sum += acc_a.digits_[i];
            if (i < acc_b.length_) sum += acc_b.digits_[i];

            acc_res.digits_[i] = (uint32_t)(sum & MAX_WORD);  // Младшие 32 бита
            carry = sum >> WORD_BITS;  // Старшие биты - перенос
        }

        // Обработка оставшегося переноса
        if (carry > 0) {
            acc_res.digits_[len] = (uint32_t)carry;
            acc_res.length_ = len + 1;
        }
        else {
            acc_res.length_ = len;
        }
        normalize(result);
        acc_res.sign_ = 1;  // Результат положительный
        return result;
    }

    // Логический сдвиг влево на bits бит
    BigInt big_lshift(const BigInt& a, size_t bits) {
        const BigIntAccess& acc_a = GET_CONST_ACCESS(a);
        if (acc_a.length_ == 0) return a;  // Сдвиг нуля дает ноль

        size_t word_shift = bits / WORD_BITS;  // Сдвиг целыми словами
        size_t bit_shift = bits % WORD_BITS;   // Сдвиг битами внутри слова

        size_t new_len = acc_a.length_ + word_shift + 1;  // +1 для возможного расширения
        BigInt result(new_len);
        BigIntAccess& acc_res = GET_ACCESS(result);
        acc_res.sign_ = acc_a.sign_;

        // Копируем данные со сдвигом на целое число слов
        for (size_t i = 0; i < acc_a.length_; ++i) {
            acc_res.digits_[i + word_shift] = acc_a.digits_[i];
        }

        // Битовый сдвиг внутри слов
        if (bit_shift > 0) {
            uint64_t carry = 0;
            for (size_t i = word_shift; i < new_len; ++i) {
                uint64_t val = ((uint64_t)acc_res.digits_[i] << bit_shift) | carry;
                acc_res.digits_[i] = (uint32_t)(val & MAX_WORD);
                carry = val >> WORD_BITS;  // Перенос в следующее слово
            }
        }

        acc_res.length_ = new_len;
        normalize(result);
        return result;
    }

    // Логический сдвиг вправо на bits бит
    BigInt big_rshift(const BigInt& a, size_t bits) {
        const BigIntAccess& acc_a = GET_CONST_ACCESS(a);
        if (acc_a.length_ == 0) return a;  // Сдвиг нуля дает ноль

        size_t word_shift = bits / WORD_BITS;  // Сдвиг целыми словами
        size_t bit_shift = bits % WORD_BITS;   // Сдвиг битами внутри слова

        if (word_shift >= acc_a.length_) return BigInt(0);  // Сдвиг больше длины -> 0

        size_t new_len = acc_a.length_ - word_shift;
        BigInt result(new_len);
        BigIntAccess& acc_res = GET_ACCESS(result);
        acc_res.sign_ = acc_a.sign_;

        // Копируем данные со сдвигом на целое число слов
        for (size_t i = 0; i < new_len; ++i) {
            acc_res.digits_[i] = acc_a.digits_[i + word_shift];
        }

        // Битовый сдвиг внутри слов
        if (bit_shift > 0) {
            for (size_t i = 0; i < new_len - 1; ++i) {
                // Объединяем биты текущего и следующего слова
                acc_res.digits_[i] = (acc_res.digits_[i] >> bit_shift) |
                    (acc_res.digits_[i + 1] << (WORD_BITS - bit_shift));
            }
            acc_res.digits_[new_len - 1] >>= bit_shift;  // Последнее слово просто сдвигаем
        }

        acc_res.length_ = new_len;
        normalize(result);
        return result;
    }

    // =========================================================================
    // МАТЕМАТИЧЕСКИЕ АЛГОРИТМЫ
    // =========================================================================

    BigInt mod_inverse_binary(const BigInt& a, const BigInt& m) {
        // Простая реализация через алгоритм Евклида
        // Используем формулу: a * x + m * y = 1

        BigInt m0 = m;
        BigInt y = BigInt::fromU64(0);
        BigInt x = BigInt::fromU64(1);

        if (m.cmp(BigInt::fromU64(1)) == 0) {
            return BigInt::fromU64(0);
        }

        BigInt a0 = a;

        while (a0.cmp(BigInt::fromU64(1)) > 0) {
            // q = a0 / m0
            BigInt q = BigInt::divmod(a0, m0, nullptr);

            // t = m0
            BigInt t = m0;

            // m0 = a0 % m0
            m0 = BigInt::modNaive(a0, m0);
            a0 = t;

            t = y;

            // y = x - q * y
            BigInt qy = BigInt::mulNaive(q, y);

            // Вычисляем x - qy
            if (x.cmp(qy) >= 0) {
                y = internal_sub(x, qy);
            }
            else {
                // Если результат отрицательный, добавляем m до тех пор, пока не станет положительным
                BigInt diff = internal_sub(qy, x);
                BigInt temp_y = m;

                while (temp_y.cmp(diff) < 0) {
                    temp_y = internal_add(temp_y, m);
                }

                y = internal_sub(temp_y, diff);
            }

            x = t;
        }

        // Убедимся, что результат в диапазоне [0, m)
        while (x.cmp(BigInt::fromU64(0)) < 0) {
            x = internal_add(x, m);
        }

        while (x.cmp(m) >= 0) {
            x = internal_sub(x, m);
        }

        return x;
    }

    // Вычисление обратного элемента по модулю 2^32 (для нечетных чисел)
    uint32_t mod_inverse_u32(uint32_t a) {
        if ((a & 1) == 0) return 0;  // Только для нечетных чисел

        // Метод Ньютона-Рафсона для вычисления a^{-1} mod 2^32
        uint32_t x = 1;
        for (int i = 0; i < 5; i++) {
            x = x * (2 - a * x);  // Итерация уточнения
        }
        return x;
    }

    // Получение i-го бита числа (0 - младший бит)
    bool get_bigint_bit(const BigInt& a, size_t index) {
        const BigIntAccess& acc_a = GET_CONST_ACCESS(a);
        size_t word_index = index / WORD_BITS;   // Индекс слова
        size_t bit_index = index % WORD_BITS;    // Индекс бита в слове

        if (word_index >= acc_a.length_) return false;  // Би
        return (acc_a.digits_[word_index] >> bit_index) & 1;  // Извлекаем нужный бит
    }

    // Подсчет количества значащих бит в числе
    size_t count_bits(const BigInt& a) {
        const BigIntAccess& acc_a = GET_CONST_ACCESS(a);
        if (acc_a.length_ == 0) return 0;  // Ноль имеет 0 бит

        // Базовое количество бит = (количество слов - 1) * 32
        size_t bits = (acc_a.length_ - 1) * WORD_BITS;
        uint32_t top_word = acc_a.digits_[acc_a.length_ - 1];  // Старшее слово

        // Добавляем биты старшего слова
        while (top_word) {
            bits++;
            top_word >>= 1;  // Сдвигаем до тех пор, пока не станет 0
        }
        return bits;
    }

    // =========================================================================
    // ДОПОЛНИТЕЛЬНЫЕ ФУНКЦИИ ДЛЯ RSA
    // =========================================================================

    // Генерация случайного BigInt заданной битовой длины
    BigInt generate_random_bigint(size_t bits) {
        if (bits == 0) return BigInt(0);

        // Определяем необходимое количество слов
        size_t words = (bits + WORD_BITS - 1) / WORD_BITS;
        size_t bits_last_word = bits % WORD_BITS;
        if (bits_last_word == 0) bits_last_word = WORD_BITS;

        BigInt result(words);
        BigIntAccess& acc = GET_ACCESS(result);

        // Генератор случайных чисел
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<uint32_t> dis(0, MAX_WORD);

        // Заполняем слова случайными значениями
        for (size_t i = 0; i < words; ++i) {
            acc.digits_[i] = dis(gen);
        }

        // Маскируем старшее слово, чтобы получить нужную битовую длину
        if (bits_last_word < WORD_BITS) {
            uint32_t mask = (1u << bits_last_word) - 1;
            acc.digits_[words - 1] &= mask;
        }

        // Устанавливаем старший бит в 1 для обеспечения нужной длины
        acc.digits_[words - 1] |= (1u << (bits_last_word - 1));

        normalize(result);
        acc.sign_ = 1;
        return result;
    }

    // Проверка, является ли число четным
    bool is_even(const BigInt& a) {
        const BigIntAccess& acc = GET_CONST_ACCESS(a);
        if (acc.length_ == 0) return true; // 0 считается четным
        return (acc.digits_[0] & 1) == 0;
    }

    // Нахождение наибольшего общего делителя (НОД) алгоритмом Евклида
    BigInt gcd_euclidean(const BigInt& a, const BigInt& b) {
        if (b.cmp(BigInt::fromU64(0)) == 0) return a;
        BigInt a_mod_b = BigInt::modNaive(a, b);
        return gcd_euclidean(b, a_mod_b);
    }

    // Генерация случайного числа в диапазоне [min, max]
    BigInt random_in_range(const BigInt& min, const BigInt& max) {
        if (max.cmp(min) <= 0) return min;

        // Вычисляем диапазон
        BigInt range = internal_sub(max, min);

        // Генерируем случайное число и берем по модулю диапазона
        size_t bits = count_bits(range);
        BigInt random_num;

        do {
            random_num = generate_random_bigint(bits);
        } while (random_num.cmp(range) >= 0);

        // Добавляем минимум
        return internal_add(random_num, min);
    }

} // namespace

BigInt exported_internal_sub(const BigInt& a, const BigInt& b) {
    return internal_sub(a, b);
}

BigInt exported_internal_add(const BigInt& a, const BigInt& b) {
    return internal_add(a, b);
}

BigInt exported_big_lshift(const BigInt& a, size_t bits) {
    return big_lshift(a, bits);
}

BigInt exported_big_rshift(const BigInt& a, size_t bits) {
    return big_rshift(a, bits);
}

BigInt exported_mod_inverse_binary(const BigInt& a, const BigInt& m) {
    return mod_inverse_binary(a, m);
}

BigInt exported_gcd_euclidean(const BigInt& a, const BigInt& b) {
    return gcd_euclidean(a, b);
}

bool exported_is_even(const BigInt& a) {
    return is_even(a);
}

size_t exported_count_bits(const BigInt& a) {
    return count_bits(a);
}

bool exported_get_bigint_bit(const BigInt& a, size_t index) {
    return get_bigint_bit(a, index);
}

BigInt exported_generate_random_bigint(size_t bits) {
    return generate_random_bigint(bits);
}

BigInt exported_random_in_range(const BigInt& min, const BigInt& max) {
    return random_in_range(min, max);
}

// =========================================================================
// РЕАЛИЗАЦИЯ МЕТОДОВ КЛАССА BigInt
// =========================================================================

// Конструктор по умолчанию - создает число с заданным количеством слов
BigInt::BigInt(size_t words) : digits_(nullptr), length_(0), sign_(0) {
    BigIntAccess& acc = GET_ACCESS(*this);
    if (words > 0) {
        acc.digits_ = new uint32_t[words]();  // Выделяем память и инициализируем нулями
        acc.length_ = words;
        acc.sign_ = 1;  // Положительное число
    }
}

// Конструктор из шестнадцатеричной строки
BigInt::BigInt(const std::string& hexstr) : digits_(nullptr), length_(0), sign_(0) {
    std::string s = hexstr;
    // Удаляем префикс "0x" или "0X" если есть
    if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s = s.substr(2);
    }

    // Пустая строка = 0
    if (s.empty()) {
        BigIntAccess& acc = GET_ACCESS(*this);
        acc.digits_ = new uint32_t[1]();
        acc.length_ = 1;
        acc.sign_ = 0;
        return;
    }

    // Вычисляем необходимое количество слов (8 hex цифр = 1 слово)
    size_t hexDigits = s.length();
    size_t words = (hexDigits + 7) / 8;
    BigIntAccess& acc = GET_ACCESS(*this);

    acc.digits_ = new uint32_t[words]();
    acc.length_ = words;
    acc.sign_ = 1;  // Положительное число

    // Парсим строку с конца (младшие разряды сначала)
    for (size_t i = 0; i < hexDigits; ++i) {
        char c = s[hexDigits - 1 - i];  // Читаем с конца строки
        if (!isxdigit(c)) {
            throw std::invalid_argument("Invalid hex character");
        }
        uint8_t value = 0;
        // Преобразуем hex символ в число
        if (c >= '0' && c <= '9') value = c - '0';
        else if (c >= 'a' && c <= 'f') value = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') value = c - 'A' + 10;
        else throw std::invalid_argument("Invalid hex digit");

        size_t wordIndex = i / 8;        // Индекс слова
        size_t bitShift = (i % 8) * 4;   // Сдвиг в слове (4 бита на hex цифру)

        // Добавляем цифру в соответствующее слово
        acc.digits_[wordIndex] |= (static_cast<uint32_t>(value) << bitShift);
    }
    normalize(*this);  // Удаляем ведущие нули
}

// Создание BigInt из десятичной строки
BigInt BigInt::fromDec(const std::string& decstr) {
    std::string s = decstr;
    if (s.empty()) return BigInt(0);

    // Удаляем все нецифровые символы
    s.erase(std::remove_if(s.begin(), s.end(), [](char c) { return !std::isdigit(c); }), s.end());
    if (s.empty()) return BigInt(0);

    BigInt result(0);  // Начинаем с нуля
    BigInt ten = BigInt::fromU64(10);  // Константа 10

    // Обрабатываем каждую цифру
    for (char c : s) {
        result = BigInt::mulNaive(result, ten);  // Умножаем текущий результат на 10
        BigInt digit = BigInt::fromU64(c - '0'); // Текущая цифра
        result = internal_add(result, digit);    // Добавляем цифру
    }
    return result;
}

// Создание BigInt из uint64_t
BigInt BigInt::fromU64(uint64_t v) {
    if (v == 0) return BigInt(0);  // Ноль

    // Определяем необходимое количество слов
    size_t words = (v > MAX_WORD) ? 2 : 1;
    BigInt result(words);
    BigIntAccess& acc_res = GET_ACCESS(result);

    // Заполняем младшее слово
    acc_res.digits_[0] = static_cast<uint32_t>(v & MAX_WORD);
    if (words > 1) {
        // Заполняем старшее слово если нужно
        acc_res.digits_[1] = static_cast<uint32_t>(v >> WORD_BITS);
    }
    normalize(result);
    return result;
}

// Конструктор копирования
BigInt::BigInt(const BigInt& other) : digits_(nullptr), length_(0), sign_(other.sign_) {
    const BigIntAccess& acc_other = GET_CONST_ACCESS(other);
    BigIntAccess& acc = GET_ACCESS(*this);

    if (acc_other.length_ > 0) {
        // Выделяем память и копируем данные
        acc.digits_ = new uint32_t[acc_other.length_];
        acc.length_ = acc_other.length_;
        std::copy(acc_other.digits_, acc_other.digits_ + acc_other.length_, acc.digits_);
    }
}

// Оператор присваивания
BigInt& BigInt::operator=(const BigInt& other) {
    if (this != &other) {
        BigIntAccess& acc = GET_ACCESS(*this);
        const BigIntAccess& acc_other = GET_CONST_ACCESS(other);

        // Освобождаем старую память
        delete[] acc.digits_;
        acc.digits_ = nullptr;
        acc.length_ = 0;
        acc.sign_ = acc_other.sign_;

        // Копируем данные если они есть
        if (acc_other.length_ > 0) {
            acc.digits_ = new uint32_t[acc_other.length_];
            acc.length_ = acc_other.length_;
            std::copy(acc_other.digits_, acc_other.digits_ + acc_other.length_, acc.digits_);
        }
    }
    return *this;
}

// Деструктор
BigInt::~BigInt() {
    BigIntAccess& acc = GET_ACCESS(*this);
    acc.digits_ = nullptr;
    acc.length_ = 0;
    acc.sign_ = 0;
    delete[] acc.digits_;  // Освобождаем память
}

// Преобразование в шестнадцатеричную строку
std::string BigInt::toHex() const {
    const BigIntAccess& acc = GET_CONST_ACCESS(*this);
    if (acc.length_ == 0 || acc.sign_ == 0) return "0";  // Ноль

    std::stringstream ss;
    ss << std::hex;

    // Первое слово выводим без ведущих нулей
    ss << acc.digits_[acc.length_ - 1];

    // Остальные слова выводим с ведущими нулями
    for (size_t i = acc.length_ - 1; i > 0; --i) {
        ss << std::setw(8) << std::setfill('0') << acc.digits_[i - 1];
    }

    std::string result = ss.str();
    // Удаляем возможные ведущие нули
    size_t start = result.find_first_not_of('0');
    if (start == std::string::npos) return "0";
    return result.substr(start);
}

// Преобразование в uint64_t (с проверкой переполнения)
uint64_t BigInt::toU64OrDie() const {
    const BigIntAccess& acc = GET_CONST_ACCESS(*this);
    if (acc.length_ > 2) throw std::overflow_error("BigInt too large for uint64_t");

    uint64_t result = 0;
    if (acc.length_ >= 1) result = acc.digits_[0];                    // Младшее слово
    if (acc.length_ >= 2) result |= static_cast<uint64_t>(acc.digits_[1]) << 32;  // Старшее слово
    return result;
}

// Сравнение двух BigInt (аналог strcmp)
int BigInt::cmp(const BigInt& other) const {
    const BigIntAccess& acc = GET_CONST_ACCESS(*this);
    const BigIntAccess& acc_other = GET_CONST_ACCESS(other);

    // Сравниваем длину (больше длина = больше число)
    if (acc.length_ > acc_other.length_) return 1;
    if (acc.length_ < acc_other.length_) return -1;

    // Поразрядное сравнение с старших разрядов
    for (size_t i = acc.length_; i > 0; --i) {
        uint32_t a = acc.digits_[i - 1];
        uint32_t b = acc_other.digits_[i - 1];
        if (a > b) return 1;
        if (a < b) return -1;
    }
    return 0;  // Равны
}

// Операторы сравнения
bool BigInt::operator==(const BigInt& other) const { return cmp(other) == 0; }
bool BigInt::operator!=(const BigInt& other) const { return cmp(other) != 0; }

// Наивное умножение 
BigInt BigInt::mulNaive(const BigInt& a, const BigInt& b) {
    const BigIntAccess& acc_a = GET_CONST_ACCESS(a);
    const BigIntAccess& acc_b = GET_CONST_ACCESS(b);

    if (acc_a.length_ == 0 || acc_b.length_ == 0) return BigInt(0);  // Умножение на 0

    size_t len_a = acc_a.length_;
    size_t len_b = acc_b.length_;
    BigInt result(len_a + len_b);  // Результат может быть длиной a+b
    BigIntAccess& acc_res = GET_ACCESS(result);

    // Умножение в столбик
    for (size_t i = 0; i < len_a; ++i) {
        uint64_t carry = 0;
        for (size_t j = 0; j < len_b; ++j) {
            // Умножаем цифры и добавляем перенос
            uint64_t product = (uint64_t)acc_a.digits_[i] * acc_b.digits_[j];
            uint64_t sum = product + acc_res.digits_[i + j] + carry;

            acc_res.digits_[i + j] = (uint32_t)(sum & MAX_WORD);  // Младшие 32 бита
            carry = sum >> WORD_BITS;  // Перенос
        }
        if (carry > 0) {
            acc_res.digits_[i + len_b] = (uint32_t)carry;  // Записываем оставшийся перенос
        }
    }

    acc_res.length_ = len_a + len_b;
    normalize(result);
    return result;
}

// Наивное взятие по модулю (последовательное вычитание)
BigInt BigInt::modNaive(const BigInt& a, const BigInt& m) {
    if (m.cmp(BigInt::fromU64(0)) == 0) throw std::invalid_argument("Division by zero");
    if (a.cmp(m) < 0) return a;  // Если a < m, результат = a

    BigInt remainder = a;  // Остаток

    // Последовательно вычитаем степени двойки модуля
    while (remainder.cmp(m) >= 0) {
        BigInt temp = m;
        size_t shift = 0;

        // Находим максимальную степень двойки, которую можно вычесть
        while (remainder.cmp(temp) >= 0) {
            temp = big_lshift(temp, 1);  // Умножаем на 2
            shift++;
        }

        // Возвращаемся на один шаг назад
        if (shift > 0) {
            temp = big_rshift(temp, 1);
            shift--;
        }

        // Вычитаем найденное значение
        remainder = internal_sub(remainder, temp);
    }

    return remainder;
}

BigInt BigInt::modExp(const BigInt& base, const BigInt& exp, const BigInt& mod) {
    if (mod.cmp(BigInt::fromU64(0)) == 0) throw std::invalid_argument("Modulus cannot be zero");
    if (mod.cmp(BigInt::fromU64(1)) == 0) return BigInt::fromU64(0);

    const BigIntAccess& acc_exp = GET_CONST_ACCESS(exp);
    if (acc_exp.length_ == 0) return BigInt::fromU64(1);

    // Если модуль нечетный (как всегда в Диффи-Хеллмане), используем Монтгомери
    if (!is_even(mod)) {
        try {
            MontgomeryCtx ctx(mod);
            return ctx.exp(base, exp);
        }
        catch (...) {
            // Если что-то пошло не так, откатимся к наивному (безопасный выход)
        }
    }

    // --- НАИВНЫЙ МЕТОД (только для четных модулей или если Монтгомери не сработал) ---
    BigInt result = BigInt::fromU64(1);
    BigInt base_val = BigInt::modNaive(base, mod);
    BigInt exp_val = exp;

    while (exp_val.cmp(BigInt::fromU64(0)) > 0) {
        if (!is_even(exp_val)) {
            result = BigInt::modNaive(BigInt::mulNaive(result, base_val), mod);
        }
        base_val = BigInt::modNaive(BigInt::mulNaive(base_val, base_val), mod);
        exp_val = big_rshift(exp_val, 1);
    }
    return result;
}

BigInt BigInt::divmod(const BigInt& a, const BigInt& b, BigInt* remainder) {
    if (b.cmp(BigInt::fromU64(0)) == 0) {
        throw std::invalid_argument("Division by zero");
    }

    if (a.cmp(b) < 0) {
        if (remainder) *remainder = a;
        return BigInt::fromU64(0);
    }

    BigInt quotient = BigInt::fromU64(0);
    BigInt dividend = a;

    while (dividend.cmp(b) >= 0) {
        BigInt temp = b;
        size_t shift = 0;

        // Находим максимальный сдвиг
        while (dividend.cmp(temp) >= 0) {
            temp = big_lshift(temp, 1);
            shift++;
            if (shift > 10000) {
                throw std::runtime_error("Too many shifts in division");
            }
        }

        // Возвращаемся на один шаг
        if (shift > 0) {
            temp = big_rshift(temp, 1);
            shift--;
        }

        // Вычитаем
        dividend = internal_sub(dividend, temp);

        // Добавляем к частному
        BigInt shift_val = BigInt::fromU64(1);
        shift_val = big_lshift(shift_val, shift);
        quotient = internal_add(quotient, shift_val);
    }

    if (remainder) *remainder = dividend;
    return quotient;
}

// =========================================================================
// РЕАЛИЗАЦИЯ КЛАССА MontgomeryCtx (КОНТЕКСТ МОНТГОМЕРИ)
// =========================================================================

// Конструктор контекста Монтгомери
MontgomeryCtx::MontgomeryCtx(const BigInt& mod) {
    const BigIntAccess& acc_mod = GET_CONST_ACCESS(mod);

    // Проверки корректности модуля
    if (mod.cmp(BigInt::fromU64(1)) <= 0) {
        throw std::runtime_error("Montgomery modulus must be > 1");
    }
    if ((acc_mod.digits_[0] & 1) == 0) {
        throw std::runtime_error("Montgomery modulus must be odd");
    }

    mod_ = std::make_unique<BigInt>(mod);  // Сохраняем модуль
    n_words_ = acc_mod.length_;            // Количество слов в модуле

    // Вычисляем R = 2^(n_words * 32) - степень двойки больше модуля
    R_ = std::make_unique<BigInt>(BigInt::fromU64(1));
    *R_ = big_lshift(*R_, n_words_ * WORD_BITS);

    try {
        // Вычисляем R^{-1} mod N через расширенный алгоритм Евклида
        R_inv_ = std::make_unique<BigInt>(mod_inverse_binary(*R_, *mod_));
    }
    catch (const std::exception& e) {
        std::cout << "Warning: R_inv calculation failed: " << e.what() << std::endl;
        // Резервный вариант - используем 1 (упрощенная реализация)
        R_inv_ = std::make_unique<BigInt>(BigInt::fromU64(1));
    }

    // Вычисляем n' = -N^{-1} mod 2^32 (для алгоритма MonPro)
    uint32_t N0 = acc_mod.digits_[0];           // Младшее слово модуля
    uint32_t N0_inv = mod_inverse_u32(N0);      // Обратное по mod 2^32
    nprime_ = (uint32_t)(0 - N0_inv);           // Отрицательное обратное
}

// Деструктор
MontgomeryCtx::~MontgomeryCtx() = default;

// Преобразование в представление Монтгомери: a_bar = a * R mod N
BigInt MontgomeryCtx::toMont(const BigInt& a) const {
    // a_bar = a * R mod N
    BigInt aR = BigInt::mulNaive(a, *R_);        // Умножаем на R
    BigInt result = BigInt::modNaive(aR, *mod_); // Берем по модулю
    return result;
}

// Обратное преобразование из представления Монтгомери: a = a_bar * R^{-1} mod N
BigInt MontgomeryCtx::fromMont(const BigInt& a_bar) const {
    // a = a_bar * R^{-1} mod N
    return BigInt::modNaive(BigInt::mulNaive(a_bar, *R_inv_), *mod_);
}

// Умножение в представлении Монтгомери (алгоритм MonPro)
BigInt MontgomeryCtx::mul(const BigInt& a_bar, const BigInt& b_bar) const {
    const BigIntAccess& acc_mod = GET_CONST_ACCESS(*mod_);
    const BigIntAccess& acc_a = GET_CONST_ACCESS(a_bar);
    const BigIntAccess& acc_b = GET_CONST_ACCESS(b_bar);

    // 1. T = a_bar * b_bar (встроенное умножение для эффективности)
    size_t len_a = acc_a.length_;
    size_t len_b = acc_b.length_;
    BigInt T(n_words_ * 2 + 1);  // Временный результат умножения
    BigIntAccess& acc_T = GET_ACCESS(T);

    // Умножение в столбик
    for (size_t i = 0; i < len_a; ++i) {
        uint64_t carry = 0;
        for (size_t j = 0; j < len_b; ++j) {
            uint64_t product = (uint64_t)acc_a.digits_[i] * acc_b.digits_[j];
            uint64_t sum = product + acc_T.digits_[i + j] + carry;
            acc_T.digits_[i + j] = (uint32_t)(sum & MAX_WORD);
            carry = sum >> WORD_BITS;
        }
        if (carry > 0) {
            acc_T.digits_[i + len_b] = (uint32_t)carry;
        }
    }

    // 2. Основной цикл редукции Монтгомери
    for (size_t i = 0; i < n_words_; ++i) {
        // m_i = T[i] * nprime mod 2^32
        uint32_t m_i = (acc_T.digits_[i] * nprime_) & MAX_WORD;
        uint64_t carry = 0;

        // T = T + m_i * N * 2^(32*i)
        for (size_t j = 0; j < n_words_; ++j) {
            uint64_t product = (uint64_t)m_i * acc_mod.digits_[j];
            uint64_t sum = (uint64_t)acc_T.digits_[i + j] + (product & MAX_WORD) + carry;
            acc_T.digits_[i + j] = (uint32_t)(sum & MAX_WORD);
            carry = (product >> WORD_BITS) + (sum >> WORD_BITS);
        }

        // Распространяем перенос на старшие слова
        for (size_t j = n_words_; carry > 0 && (i + j) < acc_T.length_; ++j) {
            uint64_t sum = (uint64_t)acc_T.digits_[i + j] + carry;
            acc_T.digits_[i + j] = (uint32_t)(sum & MAX_WORD);
            carry = sum >> WORD_BITS;
        }
    }

    // 3. U = T / R (правый сдвиг на n_words_ слов)
    BigInt U(n_words_ + 1);
    BigIntAccess& acc_U = GET_ACCESS(U);

    for (size_t i = 0; i <= n_words_; ++i) {
        if (i + n_words_ < acc_T.length_) {
            acc_U.digits_[i] = acc_T.digits_[i + n_words_];  // Берем старшие слова
        }
    }
    normalize(U);

    // 4. Финальная коррекция: если U >= N, то U = U - N
    if (U.cmp(*mod_) >= 0) {
        U = internal_sub(U, *mod_);
    }

    return U;
}

// Возведение в степень в представлении Монтгомери
BigInt MontgomeryCtx::exp(const BigInt& base, const BigInt& exp) const {
    const BigIntAccess& acc_exp = GET_CONST_ACCESS(exp);
    if (acc_exp.length_ == 0) return BigInt::fromU64(1);  // base^0 = 1

    // Преобразуем основание в представление Монтгомери
    BigInt base_mod = BigInt::modNaive(base, *mod_);
    BigInt base_bar = toMont(base_mod);

    // Преобразуем 1 в представление Монтгомери (начальное значение результата)
    BigInt result_bar = toMont(BigInt::fromU64(1));

    size_t bit_length = count_bits(exp);

    // Алгоритм square-and-multiply в пространстве Монтгомери
    for (size_t i = 0; i < bit_length; ++i) {
        if (get_bigint_bit(exp, i)) {
            // Умножаем на основание если бит установлен
            result_bar = mul(result_bar, base_bar);
        }
        // Возводим основание в квадрат
        base_bar = mul(base_bar, base_bar);
    }

    // Возвращаемся из представления Монтгомери
    return fromMont(result_bar);
}

// =========================================================================
// ВНЕШНИЕ ФУНКЦИИ (ИНТЕРФЕЙС БИБЛИОТЕКИ)
// =========================================================================

// Модульное возведение в степень (обертка)
BigInt mod_exp(const BigInt& base, const BigInt& exp, const BigInt& mod) {
    return BigInt::modExp(base, exp, mod);
}

// Инициализация контекста Монтгомери
std::unique_ptr<MontgomeryCtx> montgomery_init(const BigInt& mod) {
    return std::make_unique<MontgomeryCtx>(mod);
}

// Возведение в степень через Монтгомери (обертка)
BigInt montgomery_exp(const BigInt& base, const BigInt& exp, const MontgomeryCtx& ctx) {
    return ctx.exp(base, exp);
}

// Умножение через Монтгомери (обертка)
BigInt montgomery_mul(const BigInt& a, const BigInt& b, const MontgomeryCtx& ctx) {
    // Преобразуем оба числа в представление Монтгомери
    BigInt a_bar = ctx.toMont(a);
    BigInt b_bar = ctx.toMont(b);

    // Умножаем в пространстве Монтгомери
    BigInt result_bar = ctx.mul(a_bar, b_bar);

    // Возвращаемся из представления Монтгомери
    return ctx.fromMont(result_bar);

}