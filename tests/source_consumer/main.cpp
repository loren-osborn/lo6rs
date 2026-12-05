#include <lo6rs/lo6rs.hpp>
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()
#ifdef USE_DUKTAPE
#include <lo6rs/duktape.hpp>
#endif
#ifdef USE_NCURSES
#include <lo6rs/backends/ncurses.hpp>
#endif
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <new>
#ifndef CUSTOM_CONFIG
LO6RS_DEFINE_DEFAULT_ALLOCATOR()
#else
namespace {
constinit std::atomic<unsigned long long> provider_allocations{0}, provider_deallocations{0};
constinit std::atomic<unsigned long long> duktape_heap_allocations{0};
} // namespace
namespace lo6rs::memory {
void* allocate(std::size_t n, std::size_t alignment, std::source_location site) {
    auto p = default_allocate(n, alignment);
    ++provider_allocations;
    // The engine heap allocator lives in the private Duktape API header.
    if (std::string_view(site.file_name()).ends_with("duktape_api.hpp"))
        ++duktape_heap_allocations;
    return p;
}
void deallocate(void* p, std::size_t n, std::size_t alignment) noexcept {
    if (p)
        ++provider_deallocations;
    default_deallocate(p, n, alignment);
}
} // namespace lo6rs::memory
#endif

// Illustrate application-owned replacements for ordinary global C++ allocation.
// No exact allocation counts, layout or allocator implementation are assumed.
namespace {
std::atomic<unsigned long long> allocations{0}, deallocations{0};
void* allocate(std::size_t n) {
    for (;;) {
        if (auto p = std::malloc(n ? n : 1)) {
            ++allocations;
            return p;
        }
        auto handler = std::get_new_handler();
        if (!handler)
            throw std::bad_alloc();
        handler();
    }
}
void release(void* p) noexcept {
    if (p) {
        ++deallocations;
        std::free(p);
    }
}
} // namespace
void* operator new(std::size_t n) {
    return allocate(n);
}
void* operator new[](std::size_t n) {
    return allocate(n);
}
void operator delete(void* p) noexcept {
    release(p);
}
void operator delete[](void* p) noexcept {
    release(p);
}
void operator delete(void* p, std::size_t) noexcept {
    release(p);
}
void operator delete[](void* p, std::size_t) noexcept {
    release(p);
}

using namespace lo6rs;
struct CItem : CObject {
    int value = 7;
    LO6RS_DECLARE_CLASS(CItem, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CItem, "Item", "Item") LO6RS_PROPERTY(value, "Value", integer_type<int>(0, 10));
LO6RS_END_CLASS()
#ifdef CUSTOM_CONFIG
struct CFormatSample : CObject {
    std::int32_t number = 0x01020304;
    std::vector<std::int32_t> numbers{-2, 0x10203040};
    std::string name = "AB";
    bool flag = true;
    LO6RS_DECLARE_CLASS(CFormatSample, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CFormatSample, "FormatSample", "Format Sample")
LO6RS_PROPERTY(number, "Number", integer_type<std::int32_t>());
LO6RS_PROPERTY(numbers, "Numbers", sequence_type<std::int32_t>(integer_type<std::int32_t>()));
LO6RS_PROPERTY(name, "Name", string_type());
LO6RS_PROPERTY(flag, "Flag", boolean_type());
LO6RS_END_CLASS()
void check_format_extensions() {
    using namespace serialization;
    auto require = [](bool condition) {
        if (!condition)
            throw std::runtime_error("consumer format contract failed");
    };
    auto rejects = [](auto action) {
        try {
            action();
        } catch (const CError&) {
            return;
        }
        throw std::runtime_error("invalid consumer encoding accepted");
    };
    // Hand-authored bytes, not generated using the same codec as the writer.
    const std::string little("\x04\x03\x02\x01\x02\x00\x00\x00\xfe\xff\xff\xff\x40\x30\x20\x10",
                             16);
    const std::string big("\x01\x02\x03\x04\x02\x00\x00\x00\xff\xff\xff\xfe\x10\x20\x30\x40", 16);
    const std::string sized("\x02\x00\x00\x00"
                            "AB\x01",
                            7);
    const std::string terminated("AB\x00\x01", 4);
    const std::array expected{little + sized, big + sized, little + terminated, big + terminated};
    CFormatSample sample;
    std::size_t index = 0;
    for (auto codec : formats()) {
        const auto& bytes = expected.at(index++);
        std::ostringstream output;
        write_object(output, sample, *codec);
        require(output.str() == bytes);
        std::istringstream input(bytes);
        CFormatSample decoded;
        decoded.number = 0;
        decoded.numbers.clear();
        decoded.name.clear();
        decoded.flag = false;
        read_object(input, decoded, *codec);
        require(decoded.number == sample.number && decoded.numbers == sample.numbers &&
                decoded.name == sample.name && decoded.flag);
        // Every strict prefix must fail, without committing early properties.
        for (std::size_t length = 0; length < bytes.size(); ++length) {
            std::istringstream truncated(bytes.substr(0, length));
            CFormatSample untouched;
            untouched.number = 7;
            rejects([&] { read_object(truncated, untouched, *codec); });
            require(untouched.number == 7);
        }
        CContext limited;
        limited.m_maxString = 1;
        std::istringstream oversized(bytes);
        rejects([&] { read_object(oversized, decoded, *codec, limited); });
        if (codec->m_id == "nul" || codec->m_id == "combined") {
            auto invalid = sample;
            invalid.name = std::string("A\0B", 3);
            std::ostringstream out;
            rejects([&] { write_object(out, invalid, *codec); });
        }
    }
    require(index == expected.size());
}
#endif
bool stream_component_roundtrip();
bool reflected_serialization_roundtrip();
bool narrow_reflection_contract();
bool narrow_editor_contract();
bool narrow_tree_contract();
bool binary_document_roundtrip(const CObject& object);
int main() {
    if (!stream_component_roundtrip() || !reflected_serialization_roundtrip() ||
        !narrow_reflection_contract() || !narrow_editor_contract() || !narrow_tree_contract())
        return 1;
    try {
#ifdef CUSTOM_CONFIG
        if (serialization::formats().size() != 4 ||
            serialization::formats().front()->m_id != "binary" || provider_allocations.load() == 0)
            return 1;
        check_format_extensions();
#else
        if (serialization::formats().size() != 3)
            return 2;
#endif
        auto a = allocations.load(), d = deallocations.load();
        {
            CItem item;
            if (!binary_document_roundtrip(item))
                return 3;
            auto& format = *serialization::formats().front();
            std::stringstream stream;
            serialization::write_object(stream, item, format);
            CItem copy;
            copy.value = 0;
            serialization::read_object(stream, copy, format);
            if (copy.value != 7)
                return 3;
#ifdef USE_DUKTAPE
            auto before_a = allocations.load(), before_d = deallocations.load();
#ifdef CUSTOM_CONFIG
            auto before_heap = duktape_heap_allocations.load();
#endif
            {
                scripting::CDuktapeEngine js;
                js.bind("item", item);
                if (std::get<double>(js.evaluate("item.value=9; item.value")) != 9 ||
                    item.value != 9)
                    return 4;
            }
            if (allocations.load() <= before_a || deallocations.load() <= before_d)
                return 5;
#ifdef CUSTOM_CONFIG
            if (duktape_heap_allocations.load() <= before_heap ||
                provider_deallocations.load() == 0)
                return 9;
#endif
#endif
#ifdef USE_NCURSES
            editor::CNcursesBackend backend;
            // No terminal is needed to construct an injected backend.
            if (backend.prompt(item.classInfo().property("value"), "7"))
                return 6;
#endif
        }
        if (allocations.load() <= a || deallocations.load() <= d)
            return 7;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 8;
    }
}
