// Algebraic multigrid on a fuzzed square matrix: multigrid::Pgm and FixedCoarsening generate
// (matching, aggregation, coarse operator), the restrict/prolong operators, and solver::Multigrid
// (V/W/F/K cycles) applied for a couple of iterations.
#include "fuzz_common.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    using namespace gko;
    fz::Bytes b{data, size};
    uint8_t sel = b.u8();
    uint8_t param = b.u8();
    auto d = fz::decode_matrix(b, true);
    auto exec = fz::exec();
    try {
        auto A = fz::to_csr(d);
        auto n = d.size[0];
        auto rhs = fz::vec(n, 1.0);
        auto x = fz::vec(n, 0.0);
        if (sel % 3 == 0) {
            auto pgm = multigrid::Pgm<fz::V, fz::I>::build()
                           .with_deterministic(true)
                           .with_max_iterations(1u + param % 8)
                           .on(exec)
                           ->generate(A);
            auto coarse = pgm->get_coarse_op();
            auto cx = fz::vec(coarse->get_size()[0], 0.0);
            pgm->get_restrict_op()->apply(rhs, cx);
            auto cy = fz::vec(coarse->get_size()[0], 0.0);
            coarse->apply(cx, cy);
            pgm->get_prolong_op()->apply(cy, x);
        } else if (sel % 3 == 1) {
            // Coarse rows: every other row (sorted, unique, in range — FixedCoarsening's contract).
            array<fz::I> rows(exec, (n + 1) / 2);
            for (size_type i = 0; i < rows.get_size(); i++) rows.get_data()[i] = 2 * i;
            auto fc = multigrid::FixedCoarsening<fz::V, fz::I>::build()
                          .with_coarse_rows(rows)
                          .on(exec)
                          ->generate(A);
            auto coarse = fc->get_coarse_op();
            auto cx = fz::vec(coarse->get_size()[0], 0.0);
            fc->get_restrict_op()->apply(rhs, cx);
            fc->get_prolong_op()->apply(cx, x);
        } else {
            auto mg = solver::Multigrid::build()
                          .with_mg_level(multigrid::Pgm<fz::V, fz::I>::build().with_deterministic(true))
                          .with_max_levels(1u + param % 4)
                          .with_min_coarse_rows(2u)
                          .with_cycle(static_cast<solver::multigrid::cycle>((param >> 2) % 4))
                          .with_criteria(stop::Iteration::build().with_max_iters(2u))
                          .on(exec)
                          ->generate(A);
            mg->apply(rhs, x);
        }
    } catch (const std::exception&) {
    }
    return 0;
}
