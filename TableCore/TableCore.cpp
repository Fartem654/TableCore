#include <iostream>
#include <vector>
#include <string>
#include <random>
#include <chrono>
#include "Spreadsheet.h"
#include <clocale>

// Вспомогательная функция для генерации случайной строки
std::string generateRandomString(int minLen, int maxLen, std::mt19937& gen) {
    std::uniform_int_distribution<> lenDist(minLen, maxLen);
    std::uniform_int_distribution<> charDist('a', 'z');

    int len = lenDist(gen);
    std::string result;
    result.reserve(len);
    for (int i = 0; i < len; ++i) {
        result += static_cast<char>(charDist(gen));
    }
    return result;
}

// Вспомогательная функция для замеров
using Clock = std::chrono::high_resolution_clock;
static void printStageTime(Clock::time_point start, Clock::time_point end) {
    auto ms = std::chrono::duration<double, std::milli>(end - start).count();
    std::cout << ms << " ms" << std::endl;
}

int main() {
    setlocale(LC_ALL, "ru");
    std::mt19937 gen(42);

    Spreadsheet sheet; // Экземпляр таблицы

    std::cout << "Начинаем бенчмарк..." << std::endl;

    // Этап 1
    std::cout << "Этап 1: Настройка пустого листа и сетки. Время: ";

    auto t0 = Clock::now();

    // Высота 28 для первых 150 000 строк
    for (uint32_t r = 0; r < 150000; ++r) {
        sheet.set_row_height(r, 28);
    }

    // Ширина 160 px для первых 1000 столбцов
    for (uint32_t c = 0; c < 1000; ++c) {
        sheet.set_col_width(c, 160);
    }

    // Стиль 1 для четырех столбцов на всю высоту листа
    CellStyle style1;
    style1.bgColor = 0x111111;
    sheet.set_range_style(0, 0, 1048575, 3, style1);

    auto t1 = Clock::now();
    printStageTime(t0, t1);

    // Этап 2
    std::cout << "Этап 2: Плотный импорт данных. Время: ";

    t0 = Clock::now();

    // Генерирация пула из 100 фраз
    std::vector<std::string> stringPool(100);
    for (int i = 0; i < 100; ++i) {
        stringPool[i] = generateRandomString(25, 50, gen);
    }

    // Заполнение блока 25000 на 20 ячеек
    CellValue val;
    for (uint32_t r = 0; r < 25000; ++r) {
        for (uint32_t c = 0; c < 20; ++c) {
            if (gen() % 2 == 0) {
                val.type = CellType::Int;
                val.data.i_val = gen() % 100000;
            }
            else {
                val.type = CellType::String;
                val.data.s_val = stringPool[gen() % 100].c_str();
            }
            sheet.set_value(r, c, val);
        }
    }

    // Шапка
    CellStyle style2;
    style2.bgColor = 0x222222;
    sheet.set_range_style(0, 0, 0, 19, style2);

    // Зебра
    CellStyle style3;
    style3.bgColor = 0x333333;
    for (int i = 0; i < 5000; ++i) {
        // Красим каждую вторую строку
        uint32_t row = i * 2;
        sheet.set_range_style(row, 0, row, 19, style3);
    }

    // Точечные правки
    CellStyle style4;
    style4.textColor = 0xFF0000;
    for (int i = 0; i < 25000; ++i) {
        uint32_t r = gen() % 25000;
        uint32_t c = gen() % 20;
        sheet.set_style(r, c, style4);
    }
    t1 = Clock::now();
    printStageTime(t0, t1);

    // Этап 3
    std::cout << "Этап 3: Проверка краев листа. Время: ";

    t0 = Clock::now();
    CellStyle style5;
    style5.flags = 1;
    std::uniform_int_distribution<uint32_t> rowDist(0, 1048575);
    std::uniform_int_distribution<uint32_t> colDist(0, 16383);

    for (int i = 0; i < 20000; ++i) {
        uint32_t r = rowDist(gen);
        uint32_t c = colDist(gen);

        // Записываем значение и точечный стиль
        val.type = CellType::Double;
        val.data.d_val = 3.14159;
        sheet.set_value(r, c, val);
        sheet.set_style(r, c, style5);

        // Задаем размеры для затронутых строк/столбцов
        sheet.set_row_height(r, 45);
        sheet.set_col_width(c, 220);
    }
    t1 = Clock::now();
    printStageTime(t0, t1);

    // Этап 4
    std::cout << "Этап 4: Массовая очистка - возврат памяти. Время: ";

    t0 = Clock::now();
    // Удаляем данные и стили в зоне
    sheet.clear_range(1, 0, 8000, 19);

    // Точечная очистка 250 000 ячеек
    for (int i = 0; i < 250000; ++i) {
        uint32_t r = gen() % 25000;
        uint32_t c = gen() % 20;
        sheet.clear_cell(r, c);
    }

    // Возврат размеров к дефолту
    for (uint32_t r = 0; r < 140000; ++r) {
        sheet.set_row_height(r, 20);
    }
    for (uint32_t c = 0; c < 900; ++c) {
        sheet.set_col_width(c, 100);
    }
    t1 = Clock::now();
    printStageTime(t0, t1);

    // Этап 5
    std::cout << "Этап 5: Повторная нагрузка - проверка эффекта храповика. Время: ";

    t0 = Clock::now();
    // Новая запись 50 000 ячеек
    for (int i = 0; i < 50000; ++i) {
        uint32_t r = rowDist(gen);
        uint32_t c = colDist(gen);
        val.type = CellType::Int;
        val.data.i_val = 777;
        sheet.set_value(r, c, val);
    }

    // 1000 новых диапазонов размером 100 на 10 ячеек
    CellStyle newRangeStyle;
    newRangeStyle.bgColor = 0xABCDEF;
    for (int i = 0; i < 1000; ++i) {
        uint32_t startRow = rowDist(gen);
        uint32_t startCol = colDist(gen);
        sheet.set_range_style(startRow, startCol, startRow + 99, startCol + 9, newRangeStyle);
    }
    t1 = Clock::now();
    printStageTime(t0, t1);

    // Этап 6
    std::cout << "Этап 6: Контрольная сверка - вычисление хеша. Время: ";

    t0 = Clock::now();
    size_t controlHash = 0;

    for (int i = 0; i < 10000; ++i) {
        uint32_t r = rowDist(gen);
        uint32_t c = colDist(gen);

        // Получаем данные
        CellValue v = sheet.get_value(r, c);
        CellStyle s = sheet.get_style(r, c);
        uint16_t h = sheet.get_row_height(r);
        uint16_t w = sheet.get_col_width(c);

        // Смешиваем все полученные данные
        controlHash ^= std::hash<int>{}(static_cast<int>(v.type));
        controlHash ^= std::hash<int>{}(static_cast<int>(s.bgColor));
        controlHash ^= std::hash<uint16_t>{}(h);
        controlHash ^= std::hash<uint16_t>{}(w);
        // Сдвигаем биты, чтобы хеш был "глубже"
        controlHash = controlHash * 31 + 17;
    }
    t1 = Clock::now();
    printStageTime(t0, t1);

    std::cout << "Итоговый хеш контрольной сверки: " << controlHash << std::endl;
    std::cout << "Бенчмарк завершен." << std::endl;

    return 0;
}