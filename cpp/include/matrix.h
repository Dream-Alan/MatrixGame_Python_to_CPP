// =============================================================================
//  matrix.h —— 矩阵类型与初等行变换（对应原 common.py 的矩阵部分）
// -----------------------------------------------------------------------------
//  v1.7 的元素类型是 sympy 的 Integer / Rational / Symbol —— 也就是允许
//  "2*a+1" 这样的符号表达式。C++ 侧用 Expr（精确有理函数）替代，见 expr.h。
//
//  与 v1.4 版相比的变化：
//    * 元素类型 Fraction -> Expr
//    * is_invertible 由"高斯消元找主元"改为"求秩后与阶数比较"，
//      与原程序 v1.7 使用的 sympy Matrix.rank() 对齐（符号矩阵同样适用）
//    * 新增 matrixRank，支持任意 m×n 矩阵
//    * 行变换、单位阵、随机可逆矩阵等接口保持不变
// =============================================================================
#ifndef LAG_MATRIX_H
#define LAG_MATRIX_H

#include <string>
#include <vector>

#include "expr.h"
#include "fraction.h"

namespace lag {

class Matrix {
public:
    using Row = std::vector<Expr>;

    // ---- 构造 -------------------------------------------------------------
    Matrix() {}
    explicit Matrix(int n);                                  // n×n 全零方阵
    Matrix(int rows, int cols);                              // rows×cols 全零矩阵
    Matrix(const std::vector<Row>& data);                    // 由二维表构造

    // 生成 n 阶单位矩阵（对应 common.create_identity）
    static Matrix identity(int n);

    // 把整数二维表转成 Matrix（测试与内部构造用）
    static Matrix fromInts(const std::vector<std::vector<long long>>& values);

    // ---- 尺寸（rows()/cols() 支持任意 m×n；size() 沿用 len(mat) 的语义）----
    int rows() const { return static_cast<int>(data_.size()); }
    int size() const { return static_cast<int>(data_.size()); }
    int cols() const { return data_.empty() ? 0 : static_cast<int>(data_[0].size()); }
    bool empty() const { return data_.empty(); }
    bool isSquare() const { return rows() == cols(); }

    // ---- 元素访问（对应 Python 的 mat[i][j]）------------------------------
    Row&       operator[](int i)       { return data_[static_cast<std::size_t>(i)]; }
    const Row& operator[](int i) const { return data_[static_cast<std::size_t>(i)]; }
    Expr&      at(int i, int j)        { return data_[i][j]; }
    const Expr& at(int i, int j) const { return data_[i][j]; }

    const std::vector<Row>& data() const { return data_; }

    // 每行元素用空格分隔（调试与测试用）
    std::string toString() const;

private:
    std::vector<Row> data_;
};

// =============================================================================
//  以下函数与 common.py 一一对应
// =============================================================================

// 对应 common.is_identity：
//     for i, j: if simplify(mat[i][j] - (1 if i == j else 0)) != 0: return False
bool isIdentity(const Matrix& mat);

// 对应 common.is_invertible：sympy 用 Matrix.rank() == len(mat)
bool isInvertible(const Matrix& mat);

// 矩阵的秩，支持符号元素（对应 sympy Matrix.rank()）
int matrixRank(const Matrix& mat);

// 对应 common.matrices_equal
bool matricesEqual(const Matrix& a, const Matrix& b);

// 对应 common.generate_invertible_matrix（元素是 -3..3 的整数）
Matrix generateInvertibleMatrix(int n);

// 对应 demo_mode 里的随机整数矩阵（元素 -3..3，不要求可逆）
Matrix generateRandomMatrix(int rows, int cols);

// 随机数种子控制（便于测试复现）
void seedRandom(unsigned int seed);
void seedRandomFromEntropy();

// ---- 六种初等行变换（原地修改，对应 common.py 同名函数）-------------------
void swapRows(Matrix& mat, int i, int j);                              // 交换两行
void rowAdd(Matrix& mat, int target, int src,
            const Expr& factor = Expr(1));                             // 目标行 += factor*源行
void rowSub(Matrix& mat, int target, int src,
            const Expr& factor = Expr(1));                             // 目标行 -= factor*源行
void rowScale(Matrix& mat, int row, const Expr& factor);               // 行乘 factor
void rowDivide(Matrix& mat, int row, const Expr& divisor);             // 行除 divisor
void rowNegate(Matrix& mat, int row);                                  // 行取负

}  // namespace lag

#endif  // LAG_MATRIX_H
