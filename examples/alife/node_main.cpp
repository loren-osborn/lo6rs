#include "javascript_engine.hpp"
#include <iostream>
#include <vector>

int alife_main(int argc, char** argv);
namespace alife {
thread_local napi_env command_env = nullptr;
thread_local napi_value realm_factory = nullptr;
} // namespace alife
namespace {
void check(napi_status status) {
    if (status != napi_ok)
        throw std::runtime_error("Node CLI argument conversion failed");
}
// ALife owns process-wide catalogs and descriptors. A command is a process,
// not a reusable addon invocation or a Node worker-thread service.
napi_value run(napi_env env, napi_callback_info info) noexcept {
    try {
        static bool invoked = false;
        if (invoked)
            throw std::logic_error("ALife Node addon supports one command per process");
        invoked = true;
        std::size_t n = 2;
        napi_value args[2]{};
        check(napi_get_cb_info(env, info, &n, args, nullptr, nullptr));
        if (n != 2)
            throw std::invalid_argument("expected realm factory and CLI argument array");
        bool array{};
        check(napi_is_array(env, args[1], &array));
        if (!array)
            throw std::invalid_argument("expected CLI argument array");
        std::uint32_t length{};
        check(napi_get_array_length(env, args[1], &length));
        if (length > 1024)
            throw std::invalid_argument("too many CLI arguments");
        std::vector<std::string> storage{"lo6rs_alife_node"};
        for (std::uint32_t i = 0; i < length; ++i) {
            napi_value v{};
            std::size_t bytes{};
            check(napi_get_element(env, args[1], i, &v));
            check(napi_get_value_string_utf8(env, v, nullptr, 0, &bytes));
            std::string text(bytes + 1, '\0');
            check(napi_get_value_string_utf8(env, v, text.data(), text.size(), &bytes));
            text.resize(bytes);
            if (text.find('\0') != std::string::npos)
                throw std::invalid_argument("NUL in CLI argument");
            storage.push_back(std::move(text));
        }
        std::vector<char*> argv;
        for (auto& s : storage)
            argv.push_back(s.data());
        argv.push_back(nullptr);
        alife::command_env = env;
        alife::realm_factory = args[0];
        struct CReset {
            ~CReset() {
                alife::command_env = nullptr;
                alife::realm_factory = nullptr;
            }
        } reset;
        int code = alife_main(static_cast<int>(storage.size()), argv.data());
        napi_value result{};
        check(napi_create_int32(env, code, &result));
        return result;
    } catch (const std::exception& e) {
        napi_throw_error(env, nullptr, e.what());
    } catch (...) {
        napi_throw_error(env, nullptr, "native ALife exception");
    }
    return nullptr;
}
} // namespace
NAPI_MODULE_INIT() {
    napi_value fn{};
    if (napi_create_function(env, "run", NAPI_AUTO_LENGTH, run, nullptr, &fn) != napi_ok ||
        napi_set_named_property(env, exports, "run", fn) != napi_ok)
        return nullptr;
    return exports;
}
