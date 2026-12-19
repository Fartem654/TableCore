#pragma once
#include <cstdint>

// Тип значения в ячейке
enum class CellType : uint8_t { Empty = 0, Int = 1, Double = 2, String = 3, Formula = 4 };

// Обёртка значения для set_value / get_value
struct CellValue {
    CellType type = CellType::Empty;
    union {
        int64_t i_val;
        double d_val;
        const char* s_val;
    } data;
};

// Параметры форматирования
struct CellStyle {
    uint32_t textColor = 0;
    uint32_t bgColor = 0;
    uint16_t fontSize = 12;
    uint8_t flags = 0;

    // Переопределение сравнения для дедупликации
    bool operator==(const CellStyle& o) const {
        return textColor == o.textColor &&
            bgColor == o.bgColor &&
            fontSize == o.fontSize &&
            flags == o.flags;
    }
};

// Активная ячейка
struct Cell {
    uint16_t col;
    uint8_t type;
    uint8_t styleId;
    uint32_t styleSeq;
    union {
        int64_t i_val;
        double d_val;
        const char* s_val;
    } value;
    Cell* next;
};

// Непустая строка
struct Row {
    uint32_t rowId;
    Cell* headCell;
    Row* next;
    Row* prev;
};

// Группа строк для ускорения поиска
struct RowGroup {
    uint32_t groupId;
    Row* firstRow;
    RowGroup* next;
};

// RLE-отрезок высоты строки или ширины столбца
struct SizeNode {
    uint32_t start;
    uint32_t end;
    uint16_t value;
    SizeNode* next;
    SizeNode* prev;
};

// Уникальный стиль и диапазон его применения
struct StyleNode {
    uint16_t id;
    CellStyle style;
    StyleNode* next;
};
struct RangeNode {
    uint32_t r1, c1, r2, c2;
    StyleNode* style;
    uint32_t sequence;
    RangeNode* next;
};

// Узел уникальных строк для дедупликации текста
struct StringNode {
    char* str;
    StringNode* next;
};