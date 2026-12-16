// Reorderings on a fuzzed square matrix: experimental::reorder::Rcm, Amd, Mc64, then permute the
// matrix with the result (symmetric/rows/columns/inverse) and compose/invert permutations.
#include "fuzz_common.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    using namespace gko::experimental;
    using perm_mode = gko::matrix::permute_mode;
    fz::Bytes b{data, size};
    uint8_t sel = b.u8();
    uint8_t param = b.u8();
    auto d = fz::decode_matrix(b, true);
    auto exec = fz::exec();
    try {
        auto A = fz::to_csr(d);
        auto x = fz::vec(d.size[0], 1.0);
        auto y = fz::vec(d.size[0], 0.0);
        switch (sel % 3) {
        case 0: {
            // skip_symmetrize assumes A is symmetric (rcm.hpp); symmetrize the pattern then.
            if (param & 1) A = fz::to_csr(fz::symmetric_pattern(d));
            auto p = reorder::Rcm<fz::I>::build()
                         .with_skip_symmetrize((param & 1) != 0)
                         .with_strategy((param & 2) ? gko::reorder::starting_strategy::minimum_degree
                                                    : gko::reorder::starting_strategy::pseudo_peripheral)
                         .on(exec)
                         ->generate(A);
            auto PA = A->permute(p, static_cast<perm_mode>(param >> 4 & 7));
            PA->apply(x, y);
            auto inv = p->compute_inverse();
            auto comp = p->compose(inv);
            (void)comp;
            break;
        }
        case 1: {
            if (param & 1) A = fz::to_csr(fz::symmetric_pattern(d));
            auto p = reorder::Amd<fz::I>::build()
                         .with_skip_symmetrize((param & 1) != 0)
                         .on(exec)
                         ->generate(A);
            auto PA = A->permute(p, static_cast<perm_mode>(param >> 4 & 7));
            PA->apply(x, y);
            break;
        }
        default: {
            // Mc64 assumes a nonsingular square matrix (mc64.hpp); a nonzero diagonal gives it a
            // perfect matching, so that precondition holds structurally.
            auto d2 = fz::nonzero_diagonal(d);
            A = fz::to_csr(d2);
            auto c = reorder::Mc64<fz::V, fz::I>::build()
                         .with_strategy((param & 1) ? reorder::mc64_strategy::max_diagonal_product
                                                    : reorder::mc64_strategy::max_diagonal_sum)
                         .on(exec)
                         ->generate(A);
            auto ops = c->get_operators();
            auto rp = gko::as<gko::matrix::ScaledPermutation<fz::V, fz::I>>(ops[0]);
            auto cp = gko::as<gko::matrix::ScaledPermutation<fz::V, fz::I>>(ops[1]);
            auto PA = A->scale_permute(rp, cp);
            PA->apply(x, y);
            break;
        }
        }
    } catch (const std::exception&) {
    }
    return 0;
}
