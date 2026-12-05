#include "../noninteractive_errors.hpp"
#include <lo6rs/lo6rs.hpp>
#include <iostream>
namespace probe {
std::size_t outstanding();
void fail_after(std::size_t n);
void cancel_failure();
} // namespace probe
using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
using PairAllocator = std::pmr::polymorphic_allocator<std::pair<const int, int>>;
struct COwnedValues : CObject {
    CImage image;
    CByteBuffer bytes;
    CString label;
    std::pmr::map<int, int> values{memory::resource()};
    LO6RS_DECLARE_CLASS(COwnedValues, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(COwnedValues, "OwnedValues", "Owned values")
LO6RS_PROPERTY(image, "Image", image_type());
LO6RS_PROPERTY(bytes, "Bytes", byte_buffer_type());
LO6RS_PROPERTY(label, "Label", cstring_type(4096, true));
LO6RS_PROPERTY(values, "Values",
               (map_type<int, int, std::less<int>, PairAllocator>(integer_type<int>(),
                                                                  integer_type<int>())));
LO6RS_END_CLASS()
std::string encode(const COwnedValues& obj, const CFormat& fmt) {
    std::ostringstream out;
    write_object(out, obj, fmt);
    return out.str();
}
int main() {
    configure_noninteractive_test_errors();
    try {
        std::cerr << "owned value failure: fixture setup\n";
        COwnedValues source;
        source.image = CImage{2, 1, PixelFormat::INDEXED8, {{0, 1}}, {{1, 2, 3, 255, 4, 5, 6, 128}}};
        source.bytes.m_bytes.assign(256, 42);
        source.label = CString(std::string(180, 'a'));
        source.values = {{1, 2}, {3, 4}, {5, 6}};
        std::size_t failures = 0;
        for (auto fmt : formats()) {
            std::cerr << "owned value failure: prepare format\n";
            auto document = encode(source, *fmt);
            // Warm up format-specific static caches before counting live allocations.
            {
                COwnedValues warm;
                std::istringstream in(document);
                read_object(in, warm, *fmt);
            }
            std::cerr << "owned value failure: verify format contract\n";
            bool reached_success = false;
            for (std::size_t i = 0; i < 2048 && !reached_success; ++i) {
                const auto baseline = probe::outstanding();
                {
                    COwnedValues dest;
                    dest.bytes.m_bytes = {9, 8, 7};
                    dest.label = CString("before");
                    dest.values = {{9, 9}};
                    const auto before = encode(dest, *fmt);
                    std::istringstream in(document);
                    probe::fail_after(i);
                    try {
                        read_object(in, dest, *fmt);
                        probe::cancel_failure();
                        CHECK(encode(dest, *fmt) == document);
                        reached_success = true;
                    } catch (const std::bad_alloc&) {
                        probe::cancel_failure();
                        CHECK(encode(dest, *fmt) == before);
                        ++failures;
                    } catch (...) {
                        probe::cancel_failure();
                        throw;
                    }
                }
                CHECK(probe::outstanding() == baseline);
            }
            CHECK(reached_success);
        }
        CHECK(failures > 0);
        std::cout << "owned value failure sweep: " << failures << " allocation failures across "
                  << formats().size() << " formats\n";
    } catch (const std::exception& e) {
        probe::cancel_failure();
        std::cerr << e.what() << '\n';
        return 1;
    }
}
