// Incomplete factorizations and preconditioners on a fuzzed square matrix: factorization::Ilu/Ic/
// ParIlu/ParIlut/ParIc/ParIct, preconditioner::Jacobi (scalar and block), Lower/Upper/General/Spd
// Isai, Ilu, Ic, Sor and GaussSeidel; each is generated and applied.
#include "fuzz_common.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    fz::Bytes b{data, size};
    uint8_t sel = b.u8();
    uint8_t param = b.u8();
    auto d = fz::decode_matrix(b, true);
    auto exec = fz::exec();
    using namespace gko;
    try {
        auto A = fz::to_csr(d);
        // Isai, Sor and GaussSeidel solve with triangular parts of A, which must be nonsingular
        // (their triangular solves assert a diagonal entry); Ic needs a symmetric matrix.
        const int k = sel % 14;
        auto dd = d;
        if (k >= 7 && k <= 13 && k != 11) dd = fz::nonzero_diagonal(dd);
        if (k == 1 || k == 4 || k == 5 || k == 10) dd = fz::symmetric_pattern(dd);
        A = fz::to_csr(dd);
        std::shared_ptr<LinOp> op;
        switch (sel % 14) {
        case 0: op = factorization::Ilu<fz::V, fz::I>::build().on(exec)->generate(A); break;
        case 1: op = factorization::Ic<fz::V, fz::I>::build().on(exec)->generate(A); break;
        case 2:
            op = factorization::ParIlu<fz::V, fz::I>::build()
                     .with_iterations(1u + param % 4)
                     .on(exec)
                     ->generate(A);
            break;
        case 3:
            op = factorization::ParIlut<fz::V, fz::I>::build()
                     .with_iterations(1u + param % 4)
                     .with_fill_in_limit(1.0 + (param >> 4) / 4.0)
                     .with_approximate_select((param & 8) != 0)
                     .on(exec)
                     ->generate(A);
            break;
        case 4:
            op = factorization::ParIc<fz::V, fz::I>::build()
                     .with_iterations(1u + param % 4)
                     .on(exec)
                     ->generate(A);
            break;
        case 5:
            op = factorization::ParIct<fz::V, fz::I>::build()
                     .with_iterations(1u + param % 4)
                     .with_fill_in_limit(1.0 + (param >> 4) / 4.0)
                     .on(exec)
                     ->generate(A);
            break;
        case 6:
            op = preconditioner::Jacobi<fz::V, fz::I>::build()
                     .with_max_block_size(1u + param % 32)
                     .on(exec)
                     ->generate(A);
            break;
        case 7:
            op = preconditioner::LowerIsai<fz::V, fz::I>::build()
                     .with_sparsity_power(1 + param % 3)
                     .on(exec)
                     ->generate(A);
            break;
        case 8:
            op = preconditioner::UpperIsai<fz::V, fz::I>::build()
                     .with_sparsity_power(1 + param % 3)
                     .on(exec)
                     ->generate(A);
            break;
        case 9:
            op = preconditioner::GeneralIsai<fz::V, fz::I>::build()
                     .with_sparsity_power(1 + param % 3)
                     .on(exec)
                     ->generate(A);
            break;
        case 10:
            op = preconditioner::SpdIsai<fz::V, fz::I>::build()
                     .with_sparsity_power(1 + param % 3)
                     .on(exec)
                     ->generate(A);
            break;
        case 11:
            op = preconditioner::Ilu<>::build().on(exec)->generate(A);
            break;
        case 12:
            op = preconditioner::Sor<fz::V, fz::I>::build()
                     .with_relaxation_factor(0.2 + (param % 8) * 0.2)  // must be in (0, 2): sor.hpp
                     .with_symmetric((param & 8) != 0)
                     .on(exec)
                     ->generate(A);
            break;
        default:
            op = preconditioner::GaussSeidel<fz::V, fz::I>::build()
                     .with_symmetric((param & 8) != 0)
                     .on(exec)
                     ->generate(A);
            break;
        }
        // Factorizations are Compositions of L and U; apply what is applicable.
        auto rhs = fz::vec(d.size[0], 1.0);
        auto x = fz::vec(d.size[0], 0.0);
        op->apply(rhs, x);
    } catch (const std::exception&) {
    }
    return 0;
}
