// =============================================================================
//  matrix.cpp —— 矩阵与初等行变换的实现（严格对照原 common.py）
// =============================================================================
#include "matrix.h"

#include <random>
#include <sstream>
#include <stdexcept>

namespace lag {

namespace {

std::mt19937& rng() {
    static std::mt19937 engine(std::random_device{}());
    return engine;
}

}  // namespace

void seedRandom(unsigned int seed) { rng().seed(seed); }
void seedRandomFromEntropy() { rng().seed(std::random_device{}()); }

// -----------------------------------------------------------------------------
//  构造
// -----------------------------------------------------------------------------
Matrix::Matrix(int n)
    : data_(static_cast<std::size_t>(n), Row(static_cast<std::size_t>(n), Expr(0))) {}

Matrix::Matrix(int rows, int cols)
    : data_(static_cast<std::size_t>(rows), Row(static_cast<std::size_t>(cols), Expr(0))) {}

Matrix::Matrix(const std::vector<Row>& data) : data_(data) {}

Matrix Matrix::identity(int n) {
    Matrix m(n);
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            m[i][j] = (i == j) ? Expr(1) : Expr(0);
        }
    }
    return m;
}

Matrix Matrix::fromInts(const std::vector<std::vector<long long>>& values) {
    std::vector<Row> rows;
    rows.reserve(values.size());
    for (const auto& r : values) {
        Row row;
        row.reserve(r.size());
        for (long long v : r) row.push_back(Expr(v));
        rows.push_back(row);
    }
    return Matrix(rows);
}

std::string Matrix::toString() const {
    std::ostringstream os;
    for (std::size_t i = 0; i < data_.size(); ++i) {
        for (std::size_t j = 0; j < data_[i].size(); ++j) {
            if (j) os << ' ';
            os << data_[i][j].toString();
        }
        if (i + 1 < data_.size()) os << '\n';
    }
    return os.str();
}

// -----------------------------------------------------------------------------
//  common.is_identity
//
//  原：
//      for i in range(n):
//          for j in range(n):
//              diff = simplify(mat[i][j] - (1 if i == j else 0))
//              if diff != 0: return False
//      return True
//  C++ 里 Expr 构造时即完成归一，diff != 0 就是精确的零判定。
// -----------------------------------------------------------------------------
bool isIdentity(const Matrix& mat) {
    const int n = mat.size();
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            const Expr target = (i == j) ? Expr(1) : Expr(0);
            if (mat[i][j] - target != Expr(0)) return false;
        }
    }
    return true;
}

// -----------------------------------------------------------------------------
//  矩阵求秩（对应 sympy 的 Matrix.rank()）
//
//  在有理函数域上做消元。实现上有两个关键点，都是为了不让符号表达式爆炸：
//
//  ① **先消去分母**：把每一行乘以"该行所有分母之积"。行乘以非零标量不改变
//     秩（在有理函数域里它是个可逆运算），但之后所有元素都变成多项式，
//     消元过程中不会再出现分母层层累乘。
//
//  ② **无分式消元**：用 a[row] = a[row]*pivot - a[rank]*a[row][col] 代替
//     a[row] -= (a[row][col]/pivot) * a[rank]。这样中间结果始终保持多项式，
//     不会引入新的分母。该列恰好抵消为 0（head*pivot - pivot*head）。
//
//  另外每步都用 reduceContent() 约掉系数公约数，进一步压制规模。
// -----------------------------------------------------------------------------
namespace {

// 把整行乘以该行所有分母之积，使行内元素全部变成多项式
void clearRowDenominators(Matrix& a, int row) {
    Expr scale(1);
    bool needed = false;
    for (int j = 0; j < a.cols(); ++j) {
        const Polynomial& den = a[row][j].denominator();
        if (!(den.isConstant() && den.constantValue() == Fraction(1))) {
            scale *= Expr::fromPolynomial(den);
            needed = true;
        }
    }
    if (!needed) return;
    for (int j = 0; j < a.cols(); ++j) a[row][j] *= scale;
}

}  // namespace

int matrixRank(const Matrix& mat) {
    const int rows = mat.rows();
    const int cols = mat.cols();
    if (rows == 0 || cols == 0) return 0;

    Matrix a = mat;                     // 深拷贝，绝不改动入参
    for (int row = 0; row < rows; ++row) clearRowDenominators(a, row);

    int rank = 0;
    for (int col = 0; col < cols && rank < rows; ++col) {
        // 找主元
        int pivot = -1;
        for (int row = rank; row < rows; ++row) {
            if (!a[row][col].isZero()) { pivot = row; break; }
        }
        if (pivot == -1) continue;      // 该列全零，看下一列

        if (pivot != rank) {
            for (int j = 0; j < cols; ++j) std::swap(a[rank][j], a[pivot][j]);
        }

        const Expr pivotValue = a[rank][col];
        for (int row = rank + 1; row < rows; ++row) {
            const Expr head = a[row][col];
            if (head.isZero()) continue;
            for (int j = col; j < cols; ++j) {
                a[row][j] = (a[row][j] * pivotValue - a[rank][j] * head).reduceContent();
            }
        }
        ++rank;
    }
    return rank;
}

// -----------------------------------------------------------------------------
//  common.is_invertible —— v1.7 用秩判断
// -----------------------------------------------------------------------------
bool isInvertible(const Matrix& mat) {
    if (mat.rows() != mat.cols()) return false;      // 非方阵不讨论可逆
    return matrixRank(mat) == mat.size();
}

// -----------------------------------------------------------------------------
//  common.matrices_equal
// -----------------------------------------------------------------------------
bool matricesEqual(const Matrix& a, const Matrix& b) {
    if (a.rows() != b.rows() || a.cols() != b.cols()) return false;
    const int n = a.size();
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < a.cols(); ++j) {
            if (a[i][j] - b[i][j] != Expr(0)) return false;
        }
    }
    return true;
}

// -----------------------------------------------------------------------------
//  common.generate_invertible_matrix —— 拒绝采样
// -----------------------------------------------------------------------------
Matrix generateInvertibleMatrix(int n) {
    std::uniform_int_distribution<int> dist(-3, 3);
    for (;;) {
        Matrix mat(n);
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                mat[i][j] = Expr(static_cast<long long>(dist(rng())));
            }
        }
        if (isInvertible(mat)) return mat;
    }
}

// -----------------------------------------------------------------------------
//  demo_mode 里的随机整数矩阵（不要求可逆）
// -----------------------------------------------------------------------------
Matrix generateRandomMatrix(int rows, int cols) {
    std::uniform_int_distribution<int> dist(-3, 3);
    Matrix mat(rows, cols);
    for (int i = 0; i < rows; ++i) {
        for (int j = 0; j < cols; ++j) {
            mat[i][j] = Expr(static_cast<long long>(dist(rng())));
        }
    }
    return mat;
}

// -----------------------------------------------------------------------------
//  六种初等行变换
// -----------------------------------------------------------------------------
void swapRows(Matrix& mat, int i, int j) {
    if (i == j) return;
    const int cols = mat.cols();
    for (int k = 0; k < cols; ++k) std::swap(mat[i][k], mat[j][k]);
}

void rowAdd(Matrix& mat, int target, int src, const Expr& factor) {
    const int n = mat.cols();
    for (int k = 0; k < n; ++k) {
        mat[target][k] += factor * mat[src][k];
    }
}

void rowSub(Matrix& mat, int target, int src, const Expr& factor) {
    const int n = mat.cols();
    for (int k = 0; k < n; ++k) {
        mat[target][k] -= factor * mat[src][k];
    }
}

void rowScale(Matrix& mat, int row, const Expr& factor) {
    const int n = mat.cols();
    for (int k = 0; k < n; ++k) {
        mat[row][k] *= factor;
    }
}

void rowDivide(Matrix& mat, int row, const Expr& divisor) {
    const int n = mat.cols();
    for (int k = 0; k < n; ++k) {
        mat[row][k] /= divisor;
    }
}

void rowNegate(Matrix& mat, int row) {
    const int n = mat.cols();
    for (int k = 0; k < n; ++k) {
        mat[row][k] = -mat[row][k];
    }
}

}  // namespace lag
