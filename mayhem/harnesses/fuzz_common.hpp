// Shared helpers for the Ginkgo fuzz harnesses (ReferenceExecutor only).
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <memory>
#include <vector>

#include <ginkgo/ginkgo.hpp>

namespace fz {

using V = double;
using I = gko::int32;
using Csr = gko::matrix::Csr<V, I>;
using Vec = gko::matrix::MultiVector<V>;

// The executor is stateless across inputs (no caches an input can change), so it is shared.
inline std::shared_ptr<gko::ReferenceExecutor> exec()
{
    static auto e = gko::ReferenceExecutor::create();
    return e;
}

// Byte cursor over the fuzz input.
struct Bytes {
    const uint8_t* p;
    size_t n;
    uint8_t u8()
    {
        if (!n) return 0;
        n--;
        return *p++;
    }
    int16_t i16()
    {
        uint16_t lo = u8(), hi = u8();
        return static_cast<int16_t>(lo | (hi << 8));
    }
};

// Decodes a small sparse matrix: one byte for rows, one for cols (or square), then
// (row, col, int16 value) records. Indices are taken modulo the dimensions, so every entry is
// inside the matrix (the matrix_data invariant Csr::read and the kernels rely on); entries with
// the same position are summed like MatrixMarket assembly. Values are value/16.
inline gko::matrix_data<V, I> decode_matrix(Bytes& b, bool square, I max_dim = 48)
{
    I rows = 1 + b.u8() % max_dim;
    I cols = square ? rows : 1 + b.u8() % max_dim;
    gko::matrix_data<V, I> d{gko::dim<2>(rows, cols)};
    size_t nnz = 0;
    while (b.n >= 4 && nnz < 2048) {
        I r = b.u8() % rows;
        I c = b.u8() % cols;
        V v = b.i16() / 16.0;
        d.nonzeros.emplace_back(r, c, v);
        nnz++;
    }
    d.sum_duplicates();
    return d;
}

// Adds the transposed pattern (explicit zeros), for algorithms whose contract assumes a
// symmetric sparsity pattern (Lu symbolic_type::symmetric, Cholesky, Rcm skip_symmetrize).
inline gko::matrix_data<V, I> symmetric_pattern(const gko::matrix_data<V, I>& d)
{
    auto d2 = d;
    for (auto e : d.nonzeros) d2.nonzeros.emplace_back(e.column, e.row, 0.0);
    d2.sum_duplicates();
    return d2;
}

// Makes every diagonal entry present and nonzero, for algorithms whose contract assumes a
// nonsingular (triangular) matrix: triangular solves, Sor/GaussSeidel, Isai, Mc64.
inline gko::matrix_data<V, I> nonzero_diagonal(const gko::matrix_data<V, I>& d)
{
    auto d2 = d;
    for (I i = 0; i < static_cast<I>(std::min(d.size[0], d.size[1])); i++)
        d2.nonzeros.emplace_back(i, i, 0.0);
    d2.sum_duplicates();
    for (auto& e : d2.nonzeros)
        if (e.row == e.column && e.value == 0.0) e.value = 1.0;
    return d2;
}

inline std::shared_ptr<Csr> to_csr(const gko::matrix_data<V, I>& d)
{
    auto A = gko::share(Csr::create(exec()));
    A->read(d);
    return A;
}

inline std::unique_ptr<Vec> vec(gko::size_type n, V value)
{
    auto v = Vec::create(exec(), gko::dim<2>(n, 1));
    for (gko::size_type i = 0; i < n; i++) v->at(i, 0) = value + 0.25 * (i % 5);
    return v;
}

}  // namespace fz
