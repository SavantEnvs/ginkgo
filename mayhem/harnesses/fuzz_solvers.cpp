// Krylov and stationary solvers on a fuzzed square system: Cg, Cgs, Fcg, Bicg, Bicgstab, Gmres,
// Fgmres-style restarted Gmres, CbGmres, Idr, Gcr, Ir, Minres, UpperTrs/LowerTrs; each built with an
// iteration cap, generated on the matrix and applied to a right-hand side.
#include "fuzz_common.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    using namespace gko;
    fz::Bytes b{data, size};
    uint8_t sel = b.u8();
    uint8_t param = b.u8();
    auto d = fz::decode_matrix(b, true);
    auto exec = fz::exec();
    const unsigned iters = 1 + param % 20;
    auto crit = [&] { return stop::Iteration::build().with_max_iters(iters); };
    try {
        auto A = fz::to_csr(d);
        // Triangular solves need a nonsingular triangle (upper/lower_trs_kernels assert a diagonal).
        if (sel % 14 >= 12 && !(param & 1)) A = fz::to_csr(fz::nonzero_diagonal(d));
        std::unique_ptr<LinOp> s;
        switch (sel % 14) {
        case 0: s = solver::Cg<fz::V>::build().with_criteria(crit()).on(exec)->generate(A); break;
        case 1: s = solver::Cgs<fz::V>::build().with_criteria(crit()).on(exec)->generate(A); break;
        case 2: s = solver::Fcg<fz::V>::build().with_criteria(crit()).on(exec)->generate(A); break;
        case 3: s = solver::Bicg<fz::V>::build().with_criteria(crit()).on(exec)->generate(A); break;
        case 4: s = solver::Bicgstab<fz::V>::build().with_criteria(crit()).on(exec)->generate(A); break;
        case 5:
            s = solver::Gmres<fz::V>::build()
                    .with_criteria(crit())
                    .with_krylov_dim(1u + (param >> 3) % 8)
                    .on(exec)
                    ->generate(A);
            break;
        case 6:
            s = solver::Gmres<fz::V>::build()
                    .with_criteria(crit())
                    .with_flexible(true)
                    .with_preconditioner(preconditioner::Jacobi<fz::V, fz::I>::build().on(exec))
                    .on(exec)
                    ->generate(A);
            break;
        case 7:
            s = solver::CbGmres<fz::V>::build()
                    .with_criteria(crit())
                    .with_krylov_dim(1u + (param >> 3) % 8)
                    .with_storage_precision(static_cast<solver::cb_gmres::storage_precision>((param >> 5) % 6))
                    .on(exec)
                    ->generate(A);
            break;
        case 8:
            s = solver::Idr<fz::V>::build()
                    .with_criteria(crit())
                    .with_subspace_dim(1u + (param >> 3) % 4)
                    .with_deterministic(true)
                    .on(exec)
                    ->generate(A);
            break;
        case 9:
            s = solver::Gcr<fz::V>::build()
                    .with_criteria(crit())
                    .with_krylov_dim(1u + (param >> 3) % 8)
                    .on(exec)
                    ->generate(A);
            break;
        case 10:
            s = solver::Ir<fz::V>::build()
                    .with_criteria(crit())
                    .with_relaxation_factor(0.5)
                    .on(exec)
                    ->generate(A);
            break;
        case 11: s = solver::Minres<fz::V>::build().with_criteria(crit()).on(exec)->generate(A); break;
        case 12:
            s = solver::LowerTrs<fz::V, fz::I>::build()
                    .with_unit_diagonal((param & 1) != 0)
                    .on(exec)
                    ->generate(A);
            break;
        default:
            s = solver::UpperTrs<fz::V, fz::I>::build()
                    .with_unit_diagonal((param & 1) != 0)
                    .on(exec)
                    ->generate(A);
            break;
        }
        auto rhs = fz::vec(d.size[0], 1.0);
        auto x = fz::vec(d.size[0], 0.0);
        s->apply(rhs, x);
    } catch (const std::exception&) {
    }
    return 0;
}
