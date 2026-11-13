// =============================================================================
//  matrixgrid.cpp
// =============================================================================
#include "matrixgrid.h"

#include "textutil.h"

namespace lag {

namespace {
// 演示模式里超出方阵部分的浅灰底色（原程序用 '#f0f0f0'）
const COLORREF kGrayColumn = RGB(0xF0, 0xF0, 0xF0);
}  // namespace

MatrixGrid::MatrixGrid() {}

MatrixGrid::~MatrixGrid() {
    // 控件由 ui::Window 统一销毁，这里只需放弃句柄
}

void MatrixGrid::create(ui::Window* window, int originX, int originY,
                        int rows, int cols, int cellWidth, int cellHeight,
                        int pointSize, bool showBorder, bool clickable,
                        RowClickHandler onRowClick, int grayColumns) {
    destroy();
    window_   = window;
    rows_     = rows;
    cols_     = cols;
    cellW_    = cellWidth;
    cellH_    = cellHeight;
    grayFrom_ = grayColumns;

    ui::Style cellStyle;
    cellStyle.pointSize = pointSize;
    cellStyle.bg        = ui::matrixcolor::kNormal;
    cellStyle.fg        = ui::color::kTextDark;
    cellStyle.align     = SS_CENTER;
    cellStyle.face      = L"Arial";       // 单元格只显示数字/分数/表达式，与原程序一致用 Arial

    const UINT borderStyle = showBorder ? WS_BORDER : 0;

    cells_.assign(static_cast<std::size_t>(rows),
                  std::vector<HWND>(static_cast<std::size_t>(cols), nullptr));

    for (int i = 0; i < rows; ++i) {
        for (int j = 0; j < cols; ++j) {
            ui::Style style = cellStyle;
            if (grayFrom_ >= 0 && j >= grayFrom_) style.bg = kGrayColumn;

            const int x = originX + j * cellWidth;
            const int y = originY + i * cellHeight;
            if (clickable) {
                cells_[i][j] = window->addClickableLabel(
                    L"", x, y, cellWidth - 2, cellHeight - 2,
                    [onRowClick, i]() { if (onRowClick) onRowClick(i); },
                    style, borderStyle);
            } else {
                cells_[i][j] = window->addLabel(
                    L"", x, y, cellWidth - 2, cellHeight - 2, style, borderStyle);
            }
        }
    }
}

void MatrixGrid::update(const Matrix& matrix, int currentRow, int lastRow,
                        bool highlight) {
    if (!window_ || cells_.empty()) return;

    for (int i = 0; i < rows_ && i < matrix.rows(); ++i) {
        for (int j = 0; j < cols_ && j < matrix.cols(); ++j) {
            HWND cell = cells_[i][j];
            if (!cell) continue;

            const std::wstring text = widen(matrix[i][j].toString());
            if (window_->text(cell) != text) {
                window_->setText(cell, text);
            }

            // 先算这一列的"普通底色"（演示模式里超出方阵的列是浅灰）
            COLORREF bg = (grayFrom_ >= 0 && j >= grayFrom_) ? kGrayColumn
                                                             : ui::matrixcolor::kNormal;
            if (highlight) {
                if (currentRow >= 0 && i == currentRow)      bg = ui::matrixcolor::kCurrent;
                else if (lastRow >= 0 && i == lastRow)       bg = ui::matrixcolor::kLast;
            }
            window_->setColors(cell, ui::color::kTextDark, bg);
        }
    }
}

void MatrixGrid::destroy() {
    if (window_) {
        for (auto& row : cells_) {
            for (HWND cell : row) {
                if (cell) window_->destroyControl(cell);
            }
        }
    }
    cells_.clear();
    rows_ = 0;
    cols_ = 0;
}

}  // namespace lag
