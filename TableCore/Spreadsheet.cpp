#define _CRT_SECURE_NO_WARNINGS
#include "Spreadsheet.h"
#include <cstring>
#include <algorithm>

Spreadsheet::Spreadsheet()
    : cellPool(4096), rowPool(4096), groupPool(256), sizePool(1024),
    stylePool(64), rangePool(1024), stringNodePool(64)
{
    headRow = nullptr;
    tailRow = nullptr;
    lastRow = nullptr;
    headGroup = nullptr;
    rowSizesHead = nullptr;
    colSizesHead = nullptr;
    lastRowSize = nullptr;
    lastColSize = nullptr;
    stylesHead = nullptr;
    nextStyleId = 0;
    rangesHead = nullptr;
    nextSeq = 0;
    stringsHead = nullptr;
}

Spreadsheet::~Spreadsheet() {
    StringNode* n = stringsHead;
    while (n) {
        StringNode* next = n->next;
        delete[] n->str;
        n = next;
    }
}

RowGroup* Spreadsheet::findGroup(uint32_t gid, RowGroup*& prev) const {
    prev = nullptr;
    RowGroup* curr = headGroup;
    while (curr && curr->groupId < gid) {
        prev = curr;
        curr = curr->next;
    }
    if (curr && curr->groupId == gid) return curr;
    return nullptr;
}

Row* Spreadsheet::findRow(uint32_t rowId) const {
    uint32_t gid = rowId / 64;
    RowGroup* prevG = nullptr;
    RowGroup* g = findGroup(gid, prevG);
    if (!g) return nullptr;

    Row* curr = g->firstRow;
    while (curr && (curr->rowId / 64) == gid && curr->rowId < rowId) {
        curr = curr->next;
    }
    if (curr && curr->rowId == rowId) return curr;
    return nullptr;
}

Row* Spreadsheet::findOrCreateRow(uint32_t rowId) {
    if (lastRow && lastRow->rowId == rowId) return lastRow;
    if (lastRow && lastRow->next && lastRow->next->rowId == rowId) {
        lastRow = lastRow->next;
        return lastRow;
    }

    uint32_t gid = rowId / 64;
    RowGroup* prevG = nullptr;
    RowGroup* g = findGroup(gid, prevG);

    if (g) {
        Row* curr = g->firstRow;
        while (curr && (curr->rowId / 64) == gid && curr->rowId < rowId) {
            curr = curr->next;
        }
        if (curr && curr->rowId == rowId) {
            lastRow = curr;
            return curr;
        }

        Row* prevRow = curr ? curr->prev : tailRow;

        Row* newRow = rowPool.allocate();
        newRow->rowId = rowId;
        newRow->headCell = nullptr;
        newRow->next = curr;
        newRow->prev = prevRow;

        if (curr) curr->prev = newRow;
        else tailRow = newRow;

        if (prevRow) prevRow->next = newRow;
        else headRow = newRow;

        if (g->firstRow == curr) g->firstRow = newRow;

        lastRow = newRow;
        return newRow;
    }

    RowGroup* nextG = prevG ? prevG->next : headGroup;
    Row* nextRow = nextG ? nextG->firstRow : nullptr;
    Row* prevRow = nextRow ? nextRow->prev : tailRow;

    Row* newRow = rowPool.allocate();
    newRow->rowId = rowId;
    newRow->headCell = nullptr;
    newRow->next = nextRow;
    newRow->prev = prevRow;

    if (nextRow) nextRow->prev = newRow;
    else tailRow = newRow;

    if (prevRow) prevRow->next = newRow;
    else headRow = newRow;

    RowGroup* ng = groupPool.allocate();
    ng->groupId = gid;
    ng->firstRow = newRow;
    ng->next = nextG;

    if (prevG) prevG->next = ng;
    else headGroup = ng;

    lastRow = newRow;
    return newRow;
}

Cell* Spreadsheet::findCell(Row* row, uint16_t col) const {
    Cell* curr = row->headCell;
    while (curr && curr->col < col) curr = curr->next;
    if (curr && curr->col == col) return curr;
    return nullptr;
}

Cell* Spreadsheet::findOrCreateCell(Row* row, uint16_t col) {
    Cell* prev = nullptr;
    Cell* curr = row->headCell;
    while (curr && curr->col < col) {
        prev = curr;
        curr = curr->next;
    }
    if (curr && curr->col == col) return curr;

    Cell* newCell = cellPool.allocate();
    newCell->col = col;
    newCell->type = static_cast<uint8_t>(CellType::Empty);
    newCell->styleId = 0;
    newCell->styleSeq = 0;
    newCell->value.i_val = 0;
    newCell->next = curr;

    if (prev) prev->next = newCell;
    else row->headCell = newCell;

    return newCell;
}

void Spreadsheet::set_value(uint32_t row, uint32_t col, const CellValue& val) {
    Row* r = findRow(row);
    if (val.type == CellType::Empty) {
        if (r) {
            Cell* c = findCell(r, static_cast<uint16_t>(col));
            if (c) {
                c->type = static_cast<uint8_t>(CellType::Empty);
                c->value.i_val = 0;
            }
        }
        return;
    }

    r = findOrCreateRow(row);
    Cell* c = findOrCreateCell(r, static_cast<uint16_t>(col));
    c->type = static_cast<uint8_t>(val.type);

    if (val.type == CellType::Int) c->value.i_val = val.data.i_val;
    else if (val.type == CellType::Double) c->value.d_val = val.data.d_val;
    else if (val.type == CellType::String) {
        const char* s = internString(val.data.s_val);
        if (s) c->value.s_val = s;
        else c->type = static_cast<uint8_t>(CellType::Empty);
    }
}

CellValue Spreadsheet::get_value(uint32_t row, uint32_t col) const {
    CellValue res;
    Row* r = findRow(row);
    if (!r) return res;
    Cell* c = findCell(r, static_cast<uint16_t>(col));
    if (!c) return res;

    res.type = static_cast<CellType>(c->type);
    if (res.type == CellType::Int) res.data.i_val = c->value.i_val;
    else if (res.type == CellType::Double) res.data.d_val = c->value.d_val;
    else if (res.type == CellType::String) res.data.s_val = c->value.s_val;
    return res;
}

StyleNode* Spreadsheet::findStyleById(uint16_t id) const {
    for (StyleNode* n = stylesHead; n; n = n->next) {
        if (n->id == id) return n;
    }
    return nullptr;
}

StyleNode* Spreadsheet::getOrCreateStyle(const CellStyle& style) {
    for (StyleNode* n = stylesHead; n; n = n->next) {
        if (n->style == style) return n;
    }
    StyleNode* node = stylePool.allocate();
    node->style = style;
    node->id = ++nextStyleId;
    node->next = stylesHead;
    stylesHead = node;
    return node;
}

void Spreadsheet::set_style(uint32_t row, uint32_t col, const CellStyle& style) {
    StyleNode* sn = getOrCreateStyle(style);
    Row* r = findOrCreateRow(row);
    Cell* c = findOrCreateCell(r, static_cast<uint16_t>(col));

    c->styleId = sn->id;
    c->styleSeq = nextSeq++;
}

void Spreadsheet::set_range_style(uint32_t r1, uint32_t c1, uint32_t r2, uint32_t c2, const CellStyle& style) {
    if (r1 > r2) std::swap(r1, r2);
    if (c1 > c2) std::swap(c1, c2);

    if (r1 >= 1048576) r1 = 1048575;
    if (r2 >= 1048576) r2 = 1048575;
    if (c1 >= 16384) c1 = 16383;
    if (c2 >= 16384) c2 = 16383;

    StyleNode* sn = getOrCreateStyle(style);

    RangeNode* rn = rangePool.allocate();
    rn->r1 = r1;
    rn->c1 = c1;
    rn->r2 = r2;
    rn->c2 = c2;
    rn->style = sn;
    rn->sequence = nextSeq++;
    rn->next = rangesHead;
    rangesHead = rn;
}

CellStyle Spreadsheet::get_style(uint32_t row, uint32_t col) const {
    uint16_t pointId = 0;
    uint32_t pointSeq = 0;

    Row* r = findRow(row);
    if (r) {
        Cell* c = findCell(r, static_cast<uint16_t>(col));
        if (c && c->styleId != 0) {
            pointId = c->styleId;
            pointSeq = c->styleSeq;
        }
    }

    for (RangeNode* n = rangesHead; n; n = n->next) {
        if (row >= n->r1 && row <= n->r2 && col >= n->c1 && col <= n->c2) {
            if (pointId != 0 && pointSeq > n->sequence) {
                StyleNode* sn = findStyleById(pointId);
                if (sn) return sn->style;
                return CellStyle();
            }
            return n->style->style;
        }
    }

    if (pointId != 0) {
        StyleNode* sn = findStyleById(pointId);
        if (sn) return sn->style;
    }
    return CellStyle();
}

void Spreadsheet::removeCell(Row* row, uint16_t col) {
    Cell* prev = nullptr;
    Cell* curr = row->headCell;

    while (curr && curr->col < col) {
        prev = curr;
        curr = curr->next;
    }

    if (curr && curr->col == col) {
        if (prev) prev->next = curr->next;
        else row->headCell = curr->next;

        cellPool.deallocate(curr);

        if (row->headCell == nullptr) {
            removeRow(row);
        }
    }
}

void Spreadsheet::removeRow(Row* rowToRemove) {
    if (lastRow == rowToRemove) lastRow = nullptr;

    if (rowToRemove->prev) rowToRemove->prev->next = rowToRemove->next;
    else headRow = rowToRemove->next;

    if (rowToRemove->next) rowToRemove->next->prev = rowToRemove->prev;
    else tailRow = rowToRemove->prev;

    uint32_t gid = rowToRemove->rowId / 64;
    RowGroup* prevG = nullptr;
    RowGroup* g = findGroup(gid, prevG);
    if (g && g->firstRow == rowToRemove) {
        Row* newFirst = rowToRemove->next;
        if (newFirst && (newFirst->rowId / 64) == gid) {
            g->firstRow = newFirst;
        }
        else {
            if (prevG) prevG->next = g->next;
            else headGroup = g->next;
            groupPool.deallocate(g);
        }
    }

    rowPool.deallocate(rowToRemove);
}

void Spreadsheet::clear_cell(uint32_t row, uint32_t col) {
    Row* r = findRow(row);
    if (r) removeCell(r, static_cast<uint16_t>(col));
}

void Spreadsheet::clearRangeStyles(uint32_t r1, uint32_t c1, uint32_t r2, uint32_t c2) {
    RangeNode* newHead = nullptr;
    RangeNode* newTail = nullptr;
    RangeNode* curr = rangesHead;

    while (curr) {
        RangeNode* next = curr->next;

        uint32_t cr1 = curr->r1, cc1 = curr->c1, cr2 = curr->r2, cc2 = curr->c2;
        StyleNode* cstyle = curr->style;
        uint32_t cseq = curr->sequence;

        bool overlap = !(cr2 < r1 || cr1 > r2 || cc2 < c1 || cc1 > c2);
        if (!overlap) {
            curr->next = nullptr;
            if (!newHead) newHead = newTail = curr;
            else { newTail->next = curr; newTail = curr; }
        }
        else {
            auto addPart = [&](uint32_t pr1, uint32_t pc1, uint32_t pr2, uint32_t pc2) {
                if (pr1 > pr2 || pc1 > pc2) return;
                RangeNode* n = rangePool.allocate();
                n->r1 = pr1; n->c1 = pc1; n->r2 = pr2; n->c2 = pc2;
                n->style = cstyle;
                n->sequence = cseq;
                n->next = nullptr;
                if (!newHead) newHead = newTail = n;
                else { newTail->next = n; newTail = n; }
                };

            if (cr1 < r1) addPart(cr1, cc1, r1 - 1, cc2);
            if (cr2 > r2) addPart(r2 + 1, cc1, cr2, cc2);

            uint32_t mr1 = std::max(cr1, r1);
            uint32_t mr2 = std::min(cr2, r2);
            if (mr1 <= mr2) {
                if (cc1 < c1) addPart(mr1, cc1, mr2, c1 - 1);
                if (cc2 > c2) addPart(mr1, c2 + 1, mr2, cc2);
            }

            rangePool.deallocate(curr);
        }
        curr = next;
    }

    rangesHead = newHead;
}

void Spreadsheet::clear_range(uint32_t r1, uint32_t c1, uint32_t r2, uint32_t c2) {
    Row* curr = nullptr;
    uint32_t gid = r1 / 64;
    RowGroup* prevG = nullptr;
    RowGroup* g = findGroup(gid, prevG);
    if (g) {
        curr = g->firstRow;
        while (curr && (curr->rowId / 64) == gid && curr->rowId < r1) curr = curr->next;
    }
    else {
        RowGroup* nextG = prevG ? prevG->next : headGroup;
        curr = nextG ? nextG->firstRow : nullptr;
    }

    while (curr && curr->rowId <= r2) {
        Row* nextRow = curr->next;

        Cell* prevCell = nullptr;
        Cell* cell = curr->headCell;
        while (cell) {
            Cell* nextCell = cell->next;
            if (cell->col >= c1 && cell->col <= c2) {
                if (prevCell) prevCell->next = nextCell;
                else curr->headCell = nextCell;
                cellPool.deallocate(cell);
            }
            else {
                prevCell = cell;
            }
            cell = nextCell;
        }

        if (curr->headCell == nullptr) {
            removeRow(curr);
        }

        curr = nextRow;
    }

    clearRangeStyles(r1, c1, r2, c2);
}

uint16_t Spreadsheet::getSize(SizeNode* head, SizeNode*& cache, uint32_t idx, uint16_t defVal) const {
    if (cache && idx >= cache->start && idx <= cache->end) return cache->value;

    SizeNode* curr = head;
    if (cache && idx > cache->end) {
        curr = cache->next;
        if (!curr || curr->start > idx) return defVal;
    }

    while (curr && curr->start <= idx) {
        if (idx <= curr->end) {
            cache = curr;
            return curr->value;
        }
        curr = curr->next;
    }
    return defVal;
}

void Spreadsheet::setSize(SizeNode*& head, SizeNode*& cache, uint32_t idx, uint16_t val, uint16_t defVal) {
    if (val == defVal && cache) {
        if (idx >= cache->start && idx <= cache->end) {
            if (cache->value != defVal) {
                if (cache->start == cache->end) {
                    SizeNode* p = cache->prev;
                    SizeNode* n = cache->next;
                    if (p) p->next = n; else head = n;
                    if (n) n->prev = p;
                    SizeNode* del = cache;
                    cache = n ? n : p;
                    sizePool.deallocate(del);
                    return;
                }
                else if (idx == cache->start) {
                    cache->start++;
                    return;
                }
                else if (idx == cache->end) {
                    cache->end--;
                    return;
                }
            }
        }
        else if (idx < cache->start) {
            if (!cache->prev || idx > cache->prev->end) return;
        }
        else {
            if (!cache->next || idx < cache->next->start) return;
        }
    }

    if (val != defVal && cache && idx == cache->end + 1 && cache->value == val) {
        if (!cache->next || cache->next->start > idx) {
            cache->end = idx;
            return;
        }
    }

    SizeNode* curr = head;
    SizeNode* prev = nullptr;
    while (curr && curr->start <= idx) {
        if (idx <= curr->end) break;
        prev = curr;
        curr = curr->next;
    }

    bool inside = curr && idx >= curr->start && idx <= curr->end;

    if (val == defVal) {
        if (!inside) return;

        if (curr->start == curr->end) {
            SizeNode* p = curr->prev;
            SizeNode* n = curr->next;
            if (p) p->next = n; else head = n;
            if (n) n->prev = p;
            if (cache == curr) cache = n ? n : p;
            sizePool.deallocate(curr);
            return;
        }
        else if (idx == curr->start) {
            curr->start++;
            cache = curr;
            return;
        }
        else if (idx == curr->end) {
            curr->end--;
            cache = curr;
            return;
        }
        else {
            SizeNode* right = sizePool.allocate();
            right->start = idx + 1;
            right->end = curr->end;
            right->value = curr->value;
            right->next = curr->next;
            right->prev = curr;
            if (curr->next) curr->next->prev = right;
            curr->end = idx - 1;
            curr->next = right;
            cache = right;
            return;
        }
    }

    if (inside) {
        if (curr->value == val) { cache = curr; return; }

        uint32_t oldStart = curr->start;
        uint32_t oldEnd = curr->end;
        uint16_t oldVal = curr->value;
        SizeNode* prevNode = curr->prev;
        SizeNode* nextNode = curr->next;

        SizeNode* first = nullptr;
        SizeNode* last = nullptr;
        SizeNode* mid = nullptr;

        auto appendNew = [&](uint32_t s, uint32_t e, uint16_t v) -> SizeNode* {
            if (s > e) return nullptr;
            SizeNode* n = sizePool.allocate();
            n->start = s;
            n->end = e;
            n->value = v;
            n->prev = nullptr;
            n->next = nullptr;
            if (!first) first = last = n;
            else { last->next = n; n->prev = last; last = n; }
            return n;
            };

        if (oldStart < idx) appendNew(oldStart, idx - 1, oldVal);
        mid = appendNew(idx, idx, val);
        if (idx < oldEnd) appendNew(idx + 1, oldEnd, oldVal);

        if (prevNode) prevNode->next = first; else head = first;
        first->prev = prevNode;
        last->next = nextNode;
        if (nextNode) nextNode->prev = last;

        if (cache == curr) cache = mid;
        sizePool.deallocate(curr);

        if (prevNode && prevNode->value == first->value && prevNode->end + 1 == first->start) {
            SizeNode* del = first;
            prevNode->end = first->end;
            prevNode->next = first->next;
            if (first->next) first->next->prev = prevNode;
            if (first == last) last = prevNode;
            else first = first->next;
            if (mid == del) mid = prevNode;
            if (cache == del) cache = prevNode;
            sizePool.deallocate(del);
        }

        if (last && nextNode && last->value == nextNode->value && last->end + 1 == nextNode->start) {
            SizeNode* del = nextNode;
            last->end = nextNode->end;
            last->next = nextNode->next;
            if (nextNode->next) nextNode->next->prev = last;
            if (cache == del) cache = last;
            if (mid == del) mid = last;
            sizePool.deallocate(del);
        }

        if (mid) cache = mid;
        else if (first) cache = first;
        else cache = prevNode;
        return;
    }

    if (prev && prev->value == val && prev->end + 1 == idx) {
        prev->end = idx;
        if (curr && curr->value == val && idx + 1 == curr->start) {
            prev->end = curr->end;
            prev->next = curr->next;
            if (curr->next) curr->next->prev = prev;
            if (cache == curr) cache = prev;
            sizePool.deallocate(curr);
        }
        cache = prev;
        return;
    }

    if (curr && curr->value == val && idx + 1 == curr->start) {
        curr->start = idx;
        cache = curr;
        return;
    }

    SizeNode* node = sizePool.allocate();
    node->start = idx;
    node->end = idx;
    node->value = val;
    node->next = curr;
    node->prev = prev;
    if (prev) prev->next = node; else head = node;
    if (curr) curr->prev = node;
    cache = node;
}

void Spreadsheet::set_row_height(uint32_t row, uint16_t height) {
    setSize(rowSizesHead, lastRowSize, row, height, 20);
}

uint16_t Spreadsheet::get_row_height(uint32_t row) const {
    return getSize(rowSizesHead, lastRowSize, row, 20);
}

void Spreadsheet::set_col_width(uint32_t col, uint16_t width) {
    setSize(colSizesHead, lastColSize, col, width, 100);
}

uint16_t Spreadsheet::get_col_width(uint32_t col) const {
    return getSize(colSizesHead, lastColSize, col, 100);
}

const char* Spreadsheet::internString(const char* s) {
    if (!s) return nullptr;
    for (StringNode* n = stringsHead; n; n = n->next) {
        if (std::strcmp(n->str, s) == 0) return n->str;
    }

    size_t len = std::strlen(s);
    char* copy = new char[len + 1];
    std::memcpy(copy, s, len + 1);

    StringNode* node = stringNodePool.allocate();
    node->str = copy;
    node->next = stringsHead;
    stringsHead = node;
    return copy;
}