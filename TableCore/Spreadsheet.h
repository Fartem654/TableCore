#pragma once
#include <cstdint>
#include "PoolAlloc.h"
#include "SpreadsheetTypes.h"

class Spreadsheet {
public:
    Spreadsheet();
    ~Spreadsheet();

    void set_value(uint32_t row, uint32_t col, const CellValue& val);
    CellValue get_value(uint32_t row, uint32_t col) const;

    void set_style(uint32_t row, uint32_t col, const CellStyle& style);
    void set_range_style(uint32_t r1, uint32_t c1, uint32_t r2, uint32_t c2, const CellStyle& style);
    CellStyle get_style(uint32_t row, uint32_t col) const;

    void clear_cell(uint32_t row, uint32_t col);
    void clear_range(uint32_t r1, uint32_t c1, uint32_t r2, uint32_t c2);

    void set_row_height(uint32_t row, uint16_t height);
    uint16_t get_row_height(uint32_t row) const;
    void set_col_width(uint32_t col, uint16_t width);
    uint16_t get_col_width(uint32_t col) const;

private:
    // Пулы структур
    PoolAlloc<Cell> cellPool;
    PoolAlloc<Row> rowPool;
    PoolAlloc<RowGroup> groupPool;
    PoolAlloc<SizeNode> sizePool;
    PoolAlloc<StyleNode> stylePool;
    PoolAlloc<RangeNode> rangePool;
    PoolAlloc<StringNode> stringNodePool;

    // Указатели строк и групп строк
    Row* headRow;
    Row* tailRow;
    Row* lastRow;
    RowGroup* headGroup;

    // Вспомогательные указатели на узлы размеров
    SizeNode* rowSizesHead;
    SizeNode* colSizesHead;
    mutable SizeNode* lastRowSize;
    mutable SizeNode* lastColSize;
    
    StyleNode* stylesHead; // Указатель на начало списка уникальных стилей
    uint16_t nextStyleId; // номер следующего уникального ID стиля
    
    RangeNode* rangesHead;// Указатель на начало списка диапазонов стилей
    uint32_t nextSeq; // номер текущего изменения стиля
    
    StringNode* stringsHead; // Указатель на начало списка уникальных строк

    // Поиск группы/строки
    RowGroup* findGroup(uint32_t gid, RowGroup*& prev) const;
    Row* findRow(uint32_t rowId) const;
    Row* findOrCreateRow(uint32_t rowId);

    // Поиск/вставка ячейки
    Cell* findCell(Row* row, uint16_t col) const;
    Cell* findOrCreateCell(Row* row, uint16_t col);

    // Освобождение ячейки/строки из пула
    void removeCell(Row* row, uint16_t col);
    void removeRow(Row* rowToRemove);
    // Разрезка диапазонов
    void clearRangeStyles(uint32_t r1, uint32_t c1, uint32_t r2, uint32_t c2);

    // Дедупликация стилей
    StyleNode* getOrCreateStyle(const CellStyle& style);
    StyleNode* findStyleById(uint16_t id) const;

    // Дедупликация строк
    const char* internString(const char* str);

    // RLE-хранение размеров, сброс к дефолту удаляет узлы
    void setSize(SizeNode*& head, SizeNode*& cache, uint32_t idx, uint16_t val, uint16_t defVal);
    uint16_t getSize(SizeNode* head, SizeNode*& cache, uint32_t idx, uint16_t defVal) const;
};