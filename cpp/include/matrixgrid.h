// =============================================================================
//  matrixgrid.h —— 矩阵单元格网格
// -----------------------------------------------------------------------------
//  对应原程序里每个模式都要写一遍的那段 tkinter 代码：
//
//      for i in range(rows):
//          for j in range(cols):
//              label = tk.Label(parent, text=fmt(val), width=..., height=...,
//                               borderwidth=border, relief=relief, font=...)
//              label.grid(row=i, column=j, padx=1, pady=1)
//              label.bind('<Button-1>', lambda e, row=i: self.select_row(row))
//              if i == current_row: label.config(bg='lightgreen')
//              elif i == last_row:  label.config(bg='lightyellow')
//
//  v1.7 新增的两件事：
//    * settings["show_border"] 控制单元格边框（对应 borderwidth/relief）
//    * 演示模式支持任意 m×n；当列数 > 行数时，超出方阵的列用浅灰底显示
//
//  与 v1.4 版一样，单元格只创建一次，之后只更新文字与底色，
//  避免原程序"每次操作都销毁重建 n² 个控件"带来的闪烁。
// =============================================================================
#ifndef LAG_MATRIXGRID_H
#define LAG_MATRIXGRID_H

#include <windows.h>

#include <functional>
#include <vector>

#include "matrix.h"
#include "win32ui.h"

namespace lag {

// 对应 common.get_cell_size(n) 里的字号部分：
//     font_size = max(10, 14 - n // 2)
// （原函数还返回一个"字符宽度"，那是 tkinter 的排版单位；C++ 用像素布局，
//   宽度改由各模式的单元格像素尺寸决定，因此这里只需要字号。）
inline int matrixCellFontSize(int n) {
    const int size = 14 - n / 2;
    return size > 10 ? size : 10;
}

class MatrixGrid {
public:
    // 单元格点击回调，参数是行号（对应 select_row(row, from_mouse=True)）
    using RowClickHandler = std::function<void(int)>;

    MatrixGrid();
    ~MatrixGrid();

    // 创建 rows×cols 个单元格控件
    //   clickable     = false 时只显示、不响应点击（目标矩阵 / 左矩阵）
    //   showBorder    = 对应 settings["show_border"]
    //   grayColumns   = 从第几列开始用灰色（演示模式里超出方阵的列），-1 表示不灰
    void create(ui::Window* window, int originX, int originY, int rows, int cols,
                int cellWidth, int cellHeight, int pointSize,
                bool showBorder, bool clickable, RowClickHandler onRowClick,
                int grayColumns = -1);

    // 按矩阵内容刷新文字；highlight=true 时给当前行/上一次行上色
    void update(const Matrix& matrix, int currentRow, int lastRow, bool highlight);

    void destroy();

    int  rows() const { return rows_; }
    int  cols() const { return cols_; }
    bool created() const { return !cells_.empty(); }

    int  pixelWidth()  const { return cols_ * cellW_; }
    int  pixelHeight() const { return rows_ * cellH_; }

private:
    ui::Window*  window_ = nullptr;
    int          rows_ = 0;
    int          cols_ = 0;
    int          cellW_ = 0;
    int          cellH_ = 0;
    int          grayFrom_ = -1;
    std::vector<std::vector<HWND>> cells_;
};

}  // namespace lag

#endif  // LAG_MATRIXGRID_H
