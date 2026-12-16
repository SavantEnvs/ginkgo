// Csr operations on a fuzzed matrix: read, spmv, advanced spmv, SpGEMM (A*A), SpGEAM, transpose,
// conj-transpose, sort/is_sorted, diagonal extraction, write.
#include "fuzz_common.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    fz::Bytes b{data, size};
    uint8_t sel = b.u8();
    auto d = fz::decode_matrix(b, (sel & 1) != 0);
    try {
        auto exec = fz::exec();
        auto A = fz::to_csr(d);
        auto x = fz::vec(d.size[1], 1.0);
        auto y = fz::vec(d.size[0], 0.5);
        A->apply(x, y);
        auto alpha = gko::initialize<fz::Vec>({2.0}, exec);
        auto beta = gko::initialize<fz::Vec>({-1.0}, exec);
        A->apply(alpha, x, beta, y);
        auto At = gko::as<fz::Csr>(A->transpose());
        auto Ah = gko::as<fz::Csr>(A->conj_transpose());
        // SpGEMM: A^T * A is always defined; then with reuse info and value update.
        auto P = At->multiply(A);
        auto reuse = At->multiply_reuse(A);
        reuse.second.update_values(At, A, reuse.first);
        // SpGEAM: Q = 2 * P - (A^T A), and fused multiply-add 2 * A^T A - P.
        auto Q = P->scale_add(alpha, beta, reuse.first);
        auto R = At->multiply_add(alpha, A, beta, Q);
        (void)R;
        if (!A->is_sorted_by_column_index()) A->sort_by_column_index();
        if (d.size[0] == d.size[1]) {
            auto diag = A->extract_diagonal();
            auto inv = A->compute_absolute();
            (void)diag;
            (void)inv;
        }
        gko::matrix_data<fz::V, fz::I> out;
        Q->write(out);
        (void)Ah;
    } catch (const std::exception&) {
    }
    return 0;
}
