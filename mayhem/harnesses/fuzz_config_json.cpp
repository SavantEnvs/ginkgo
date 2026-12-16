// JSON solver configuration: nlohmann::json -> gko::ext::config::parse_json -> gko::config::parse,
// then generate the configured LinOp on a fixed SPD matrix and apply it.
#include <string>

#include <nlohmann/json.hpp>

#include <ginkgo/extensions/config/json_config.hpp>

#include "fuzz_common.hpp"

static std::shared_ptr<fz::Csr> fixed_matrix()
{
    // 2D 5-point Laplacian on an 8x8 grid (64 rows): SPD and large enough for multigrid levels.
    static std::shared_ptr<fz::Csr> A = [] {
        const int g = 8;
        gko::matrix_data<fz::V, fz::I> d{gko::dim<2>(g * g, g * g)};
        for (int i = 0; i < g; i++) {
            for (int j = 0; j < g; j++) {
                int r = i * g + j;
                d.nonzeros.emplace_back(r, r, 4.0);
                if (i > 0) d.nonzeros.emplace_back(r, r - g, -1.0);
                if (i < g - 1) d.nonzeros.emplace_back(r, r + g, -1.0);
                if (j > 0) d.nonzeros.emplace_back(r, r - 1, -1.0);
                if (j < g - 1) d.nonzeros.emplace_back(r, r + 1, -1.0);
            }
        }
        d.sort_row_major();
        return fz::to_csr(d);
    }();
    return A;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    nlohmann::json j = nlohmann::json::parse(data, data + size, nullptr, false);
    if (j.is_discarded()) return 0;
    try {
        auto cfg = gko::ext::config::parse_json(j);
        auto td = gko::config::make_type_descriptor<fz::V, fz::I>();
        auto factory = gko::config::parse(cfg, gko::config::registry(), td).on(fz::exec());
        auto A = fixed_matrix();
        auto op = factory->generate(A);
        auto n = A->get_size()[0];
        auto b = fz::vec(n, 1.0);
        auto x = fz::vec(n, 0.0);
        op->apply(b, x);
    } catch (const std::exception&) {
    }
    return 0;
}
