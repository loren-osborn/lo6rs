#include <lo6rs/binary/document.hpp>
#include <iostream>
#include <iterator>

using namespace lo6rs;
using namespace lo6rs::serialization;

namespace {
struct CRecord : CObject {
    int m_value = 42;
    LO6RS_DECLARE_CLASS(CRecord, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CRecord, "Record", "Record")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_END_CLASS()
class CNonseekable : public std::streambuf {
    std::string m_bytes;

public:
    explicit CNonseekable(std::string bytes) : m_bytes(std::move(bytes)) {
        setg(m_bytes.data(), m_bytes.data(), m_bytes.data() + m_bytes.size());
    }
};
void patch_offset(std::string& bytes, std::size_t pos, std::uint64_t value) {
    for (unsigned i = 0; i < 8; ++i)
        bytes.at(pos + i) = static_cast<char>(value >> (8 * i));
}
void reject_before_payload(const CCompiledBinaryFormat& format, const std::string& bytes) {
    CNonseekable buffer(bytes + "tail");
    std::istream in(&buffer);
    bool rejected_bool = false;
    try {
        (void)format.inspect(in);
    } catch (const CLegacyException&) {
        rejected_bool = true;
    }
    if (!rejected_bool)
        throw std::runtime_error("invalid section directory accepted");
    std::string unread{std::istreambuf_iterator<char>(in), {}};
    if (unread != bytes.substr(44) + "tail")
        throw std::runtime_error("invalid section directory consumed payload bytes");
}
void check(bool condition_bool, const char* message) {
    if (!condition_bool)
        throw std::runtime_error(message);
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("invalid staged document accepted");
}
// A host transaction backed by a private staging area. The public snapshot
// changes only on successful commit, and failures can be injected at each step.
class CTestDestination : public CBinarySectionDestination {
public:
    CBinarySectionBuffers m_pending, m_published;
    std::size_t m_calls{}, m_failAt{}, m_rollbacks{};
    void step() {
        if (++m_calls == m_failAt)
            throw CLegacyException("injected publication failure");
    }
    void stageHeader(std::string_view bytes) override {
        step();
        m_pending.m_header = bytes;
    }
    void stageSection(std::string_view name, std::string_view bytes) override {
        step();
        m_pending.m_sections.emplace(name, bytes);
    }
    void commit() override {
        step();
        m_published = std::move(m_pending);
    }
    void rollback() noexcept override {
        ++m_rollbacks;
        m_pending.m_header.clear();
        m_pending.m_sections.clear();
    }
};
void segmented_input() {
    const std::string first("a\0", 2), last("\xffz", 2);
    binary_detail::CSectionBufferInput buffer({{}, first, {}, {}, last, {}}, 4);
    std::istream in(&buffer);
    check(in.peek() == 'a' && in.get() == 'a', "segment peek/consume mismatch");
    std::array<char, 3> tail{};
    check(bool(in.read(tail.data(), 3)) &&
              std::string(tail.data(), tail.size()) == first.substr(1) + last,
          "segmented bulk read crossed empty segment incorrectly");
    check(in.peek() == EOF && buffer.size() == 4, "segmented input extent mismatch");
    binary_detail::CSectionBufferInput empty({{}, {}}, 0);
    check(empty.sgetc() == EOF && empty.sbumpc() == EOF, "empty segmented input");
}
void independent_buffers() {
    CRecord record;
    const auto verify = [&](const CCompiledBinaryFormat& format) {
        const auto staged = format.encodeGraphSections(record);
        check(staged.m_sections.size() == 3, "incorrect independent section inventory");
        check(staged.m_sections.contains("strings") && staged.m_sections.contains("classes") &&
                  staged.m_sections.contains("objects"),
              "missing named section");
        std::ostringstream out;
        format.writeGraph(out, record);
        check(format.joinSections(staged) == out.str(), "staging changed legacy bytes");
        auto graph = format.readGraphSections(staged);
        check(dynamic_cast<CRecord&>(graph.root()).m_value == record.m_value,
              "independent graph reconstruction failed");
        check(format.joinSections(format.encodeGraphSections(graph)) == out.str(),
              "owned graph staging changed bytes");
        std::ostringstream tree_out;
        format.writeTree(tree_out, record);
        const auto tree = format.encodeTreeSections(record);
        check(format.joinSections(tree) == tree_out.str(), "tree staging changed bytes");
        check(dynamic_cast<CRecord&>(*format.readTreeSections(tree)).m_value == 42,
              "staged tree reconstruction failed");
        CRecord other;
        other.m_value = 17;
        const std::array<const CObject*, 2> roots{&record, &other};
        const auto forest = format.encodeForestSections(roots);
        check(format.joinSections(forest) == format.encodeTreeSection(roots),
              "forest staging changed bytes");
        check(format.readForestSections(forest).size() == 2, "forest reconstruction failed");
        check(format.readForestSections(format.encodeForestSections({})).empty(),
              "empty staged forest failed");
        const auto direct = format.encodeObjectSections(record);
        check(format.joinSections(direct) == format.encodeObject(record),
              "direct object staging changed bytes");
        CRecord destination;
        destination.m_value = -1;
        format.readObjectSections(direct, destination);
        check(destination.m_value == 42, "staged direct reconstruction failed");
        destination.m_value = -1;
        rejects([&] { format.readObjectSections(tree, destination); });
        check(destination.m_value == -1, "failed staged read modified destination");
        rejects([&] { (void)format.readTreeSections(staged); });
        std::size_t calls = 0;
        const auto source = [&](std::string_view name,
                                std::size_t extent) -> std::optional<std::string> {
            ++calls;
            const auto& bytes = staged.m_sections.find(name)->second;
            check(bytes.size() == extent, "source extent disagrees with directory");
            return bytes;
        };
        const auto loaded = format.loadSections(staged.m_header, source);
        check(loaded.m_sections == staged.m_sections && calls == 3,
              "routed sections not reconstructed");
        check(format.joinSections(loaded) == out.str(), "routed section bytes changed");
        calls = 0;
        auto bad_header = staged.m_header;
        bad_header[0] ^= 1;
        rejects([&] { (void)format.loadSections(bad_header, source); });
        check(calls == 0, "invalid header invoked source");
        CContext route_limits;
        route_limits.limits().m_maxGraphBytes = out.str().size() - 1;
        rejects([&] { (void)format.loadSections(staged.m_header, source, route_limits); });
        check(calls == 0, "over-budget header invoked source");
        rejects([&] { (void)format.loadSections(staged.m_header, {}); });
        rejects([&] {
            (void)format.loadSections(
                staged.m_header,
                [](std::string_view, std::size_t) -> std::optional<std::string> { return {}; });
        });
        rejects([&] {
            (void)format.loadSections(staged.m_header, [](std::string_view, std::size_t extent) {
                return std::string(extent + 1, 'x');
            });
        });
        CTestDestination sink;
        format.publishSections(staged, sink);
        check(sink.m_published.m_header == staged.m_header &&
                  sink.m_published.m_sections == staged.m_sections && sink.m_calls == 5 &&
                  sink.m_rollbacks == 0,
              "transaction did not publish complete snapshot");
        for (std::size_t fail_at = 1; fail_at <= 5; ++fail_at) {
            CTestDestination failed;
            failed.m_published.m_header = "previous";
            failed.m_failAt = fail_at;
            rejects([&] { format.publishSections(staged, failed); });
            check(failed.m_rollbacks == 1 && failed.m_calls == fail_at &&
                      failed.m_pending.m_header.empty() && failed.m_pending.m_sections.empty() &&
                      failed.m_published.m_header == "previous",
                  "failed publication was not rolled back");
        }
        CTestDestination untouched;
        auto invalid = staged;
        invalid.m_sections.erase("classes");
        rejects([&] { format.publishSections(invalid, untouched); });
        check(untouched.m_calls == 0 && untouched.m_rollbacks == 0,
              "invalid section inventory reached transaction");
        auto broken = staged;
        broken.m_sections.erase("classes");
        rejects([&] { (void)format.readGraphSections(broken); });
        broken = staged;
        broken.m_sections.emplace("unexpected", "");
        rejects([&] { (void)format.joinSections(broken); });
        broken = staged;
        broken.m_sections.at("classes").pop_back();
        broken.m_sections.at("objects").push_back('x'); // total unchanged; individual extent wrong
        rejects([&] { (void)format.readGraphSections(broken); });
        broken = staged;
        broken.m_header.pop_back();
        rejects([&] { (void)format.joinSections(broken); });
        broken = staged;
        broken.m_header.at(0) ^= 1;
        rejects([&] { (void)format.joinSections(broken); });
        CContext limits;
        limits.limits().m_maxGraphBytes = out.str().size() - 1;
        rejects([&] { (void)format.joinSections(staged, limits); });
        rejects([&] { (void)format.encodeGraphSections(record, limits); });
    };
    verify(default_binary_format());
    auto reversed = CBinaryConfiguration::dictionary();
    reversed.m_revision = 2;
    reversed.m_sectionOrder = {"objects", "classes", "strings"};
    verify(CCompiledBinaryFormat(reversed));
    const CCompiledBinaryFormat bare(CBinaryConfiguration::packed());
    rejects([&] { (void)bare.encodeGraphSections(record); });
    rejects([&] { (void)bare.encodeTreeSections(record); });
    rejects([&] { (void)bare.encodeForestSections({}); });
    rejects([&] { (void)bare.encodeObjectSections(record); });
}
} // namespace

int main() {
    try {
        segmented_input();
        independent_buffers();
        CRecord record;
        auto config = CBinaryConfiguration::packed();
        config.m_magic = "SECT";
        CCompiledBinaryFormat external(config);
        auto bytes = external.encodeObject(record);
        // The strings slot is disabled. A nonzero offset is invalid, even
        // if it points to the beginning of an otherwise valid object body.
        patch_offset(bytes, 12, 44);
        reject_before_payload(external, bytes);
        const auto& dictionary = default_binary_format();
        bytes = dictionary.encodeObject(record);
        // The last section extends beyond the document; the header is enough
        // to reject it without consuming the earlier string section.
        patch_offset(bytes, 28, bytes.size() + 1);
        reject_before_payload(dictionary, bytes);
        std::cout << "binary section directory: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
