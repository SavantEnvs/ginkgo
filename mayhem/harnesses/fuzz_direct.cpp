// Sparse direct factorizations on a fuzzed square matrix: experimental::factorization::Lu
// (general / near_symmetric / symmetric symbolic algorithms) and Cholesky, plus the
// experimental::solver::Direct solver built on them, applied to a right-hand side.
#include "fuzz_common.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    using namespace gko::experimental;
    fz::Bytes b{data, size};
    uint8_t sel = b.u8();
    auto d = fz::decode_matrix(b, true);
    auto exec = fz::exec();
    try {
        auto A = fz::to_csr(d);
        std::shared_ptr<gko::LinOpFactory> fact;
        switch (sel % 4) {
        case 0:
            fact = factorization::Lu<fz::V, fz::I>::build()
                       .with_symbolic_algorithm(factorization::symbolic_type::general)
                       .on(exec);
            break;
        case 1:
            fact = factorization::Lu<fz::V, fz::I>::build()
                       .with_symbolic_algorithm(factorization::symbolic_type::near_symmetric)
                       .on(exec);
            break;
        case 2: {
            // The symmetric algorithm requires a symmetric sparsity pattern (lu.hpp);
            // symmetrize the pattern so the precondition holds.
            auto d2 = fz::symmetric_pattern(d);
            A = fz::to_csr(d2);
            fact = factorization::Lu<fz::V, fz::I>::build()
                       .with_symbolic_algorithm(factorization::symbolic_type::symmetric)
                       .on(exec);
            break;
        }
        default:
            // Cholesky is for symmetric (positive-definite) matrices (cholesky.hpp).
            A = fz::to_csr(fz::symmetric_pattern(d));
            fact = factorization::Cholesky<fz::V, fz::I>::build().on(exec);
            break;
        }
        auto f = fact->generate(A);
        auto direct = solver::Direct<fz::V, fz::I>::build()
                          .with_factorization(fact)
                          .on(exec)
                          ->generate(A);
        auto rhs = fz::vec(d.size[0], 1.0);
        auto x = fz::vec(d.size[0], 0.0);
        direct->apply(rhs, x);
        (void)f;
    } catch (const std::exception&) {
    }
    return 0;
}
