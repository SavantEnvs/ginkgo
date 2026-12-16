// Matrix format conversions: read the fuzzed matrix into Coo/Ell/Hybrid/Sellp/Fbcsr/SparsityCsr/
// Dense, apply each, convert to Csr and back, and write it out.
#include "fuzz_common.hpp"

template <typename Mtx>
static void exercise(const gko::matrix_data<fz::V, fz::I>& d, std::unique_ptr<Mtx> m)
{
    auto exec = fz::exec();
    m->read(d);
    auto x = fz::vec(d.size[1], 1.0);
    auto y = fz::vec(d.size[0], 0.0);
    m->apply(x, y);
    auto csr = fz::Csr::create(exec);
    m->convert_to(csr);
    auto back = Mtx::create(exec);
    csr->convert_to(back);
    gko::matrix_data<fz::V, fz::I> out;
    back->write(out);
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    fz::Bytes b{data, size};
    uint8_t sel = b.u8();
    uint8_t param = b.u8();
    auto d = fz::decode_matrix(b, false);
    auto exec = fz::exec();
    try {
        switch (sel % 8) {
        case 0: exercise(d, gko::matrix::Coo<fz::V, fz::I>::create(exec)); break;
        case 1: exercise(d, gko::matrix::Ell<fz::V, fz::I>::create(exec)); break;
        case 2: {
            using H = gko::matrix::Hybrid<fz::V, fz::I>;
            std::shared_ptr<typename H::strategy_type> st;
            switch (param % 4) {
            case 0: st = std::make_shared<typename H::automatic>(); break;
            case 1: st = std::make_shared<typename H::imbalance_limit>(0.5); break;
            case 2: st = std::make_shared<typename H::column_limit>(param % 7); break;
            default: st = std::make_shared<typename H::minimal_storage_limit>(); break;
            }
            exercise(d, H::create(exec, gko::dim<2>{}, 0, st));
            break;
        }
        case 3: exercise(d, gko::matrix::Sellp<fz::V, fz::I>::create(exec)); break;
        case 4: {
            // Fbcsr needs dimensions divisible by the block size.
            int bs = 1 + param % 4;
            auto d2 = d;
            d2.size = gko::dim<2>((d.size[0] + bs - 1) / bs * bs, (d.size[1] + bs - 1) / bs * bs);
            exercise(d2, gko::matrix::Fbcsr<fz::V, fz::I>::create(exec, bs));
            break;
        }
        case 5: {
            auto s = gko::matrix::SparsityCsr<fz::V, fz::I>::create(exec);
            s->read(d);
            auto x = fz::vec(d.size[1], 1.0);
            auto y = fz::vec(d.size[0], 0.0);
            s->apply(x, y);
            auto t = s->transpose();
            if (d.size[0] == d.size[1]) s->to_adjacency_matrix();
            break;
        }
        case 6: exercise(d, gko::matrix::Dense<fz::V>::create(exec)); break;
        default: {
            auto csr = fz::to_csr(d);
            auto coo = gko::matrix::Coo<fz::V, fz::I>::create(exec);
            csr->convert_to(coo);
            auto ell = gko::matrix::Ell<fz::V, fz::I>::create(exec);
            csr->convert_to(ell);
            auto sellp = gko::matrix::Sellp<fz::V, fz::I>::create(exec);
            csr->convert_to(sellp);
            auto hyb = gko::matrix::Hybrid<fz::V, fz::I>::create(exec);
            csr->convert_to(hyb);
            auto dense = gko::matrix::Dense<fz::V>::create(exec);
            hyb->convert_to(dense);
            dense->convert_to(coo);
            coo->convert_to(csr);
            ell->convert_to(csr);
            sellp->convert_to(csr);
            hyb->convert_to(csr);
            break;
        }
        }
    } catch (const std::exception&) {
    }
    return 0;
}
