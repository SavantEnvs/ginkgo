// MatrixMarket / Ginkgo-binary reader (core/base/mtx_io.cpp): read_generic_raw, then the writers
// and a re-read of their output, then Csr::read + apply on what the reader accepted.
#include <sstream>
#include <string>

#include "fuzz_common.hpp"

template <typename ValueType, typename IndexType>
static void run(const std::string& in)
{
    std::istringstream is(in);
    gko::matrix_data<ValueType, IndexType> d;
    try {
        d = gko::read_generic_raw<ValueType, IndexType>(is);
    } catch (const std::exception&) {
        return;
    }
    try {
        std::ostringstream os;
        gko::write_raw(os, d, gko::layout_type::coordinate);
        std::istringstream is2(os.str());
        auto d2 = gko::read_raw<ValueType, IndexType>(is2);
        std::ostringstream ob;
        gko::write_binary_raw(ob, d2);
        std::istringstream ib(ob.str());
        gko::read_binary_raw<ValueType, IndexType>(ib);
    } catch (const std::exception&) {
    }
    // Hand the accepted data to a matrix exactly as gko::read<Csr> does and use it.
    if (d.size[0] > 4096 || d.size[1] > 4096) return;
    try {
        auto exec = fz::exec();
        auto A = gko::matrix::Csr<ValueType, IndexType>::create(exec);
        A->read(d);
        using vec = gko::matrix::MultiVector<ValueType>;
        auto b = vec::create(exec, gko::dim<2>(d.size[1], 1));
        for (gko::size_type i = 0; i < d.size[1]; i++) b->at(i, 0) = ValueType{1};
        auto x = vec::create(exec, gko::dim<2>(d.size[0], 1));
        A->apply(b, x);
    } catch (const std::exception&) {
    }
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (size < 1) return 0;
    // The first byte picks the value/index types the reader is instantiated for.
    std::string in(reinterpret_cast<const char*>(data + 1), size - 1);
    switch (data[0] % 4) {
    case 0: run<double, gko::int32>(in); break;
    case 1: run<float, gko::int64>(in); break;
    case 2: run<std::complex<double>, gko::int32>(in); break;
    default: run<std::complex<float>, gko::int64>(in); break;
    }
    return 0;
}
