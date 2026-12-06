#include "javascript_engine.hpp"
#include <iostream>
#include <vector>

int alife_main(int argc, char** argv_ptr);
namespace alife {
thread_local napi_env g_pCommandEnv = nullptr;
thread_local napi_value g_pRealmFactory = nullptr;
} // namespace alife
namespace {
void check(napi_status status) {
    if (status != napi_ok)
        throw std::runtime_error("Node CLI argument conversion failed");
}
// ALife owns process-wide catalogs and descriptors. A command is a process,
// not a reusable addon invocation or a Node worker-thread service.
napi_value run(napi_env env_ptr, napi_callback_info info_ptr) noexcept {
    try {
        static bool invoked_bool = false;
        if (invoked_bool)
            throw std::logic_error("ALife Node addon supports one command per process");
        invoked_bool = true;
        std::size_t n = 2;
        napi_value args[2]{};
        check(napi_get_cb_info(env_ptr, info_ptr, &n, args, nullptr, nullptr));
        if (n != 2)
            throw std::invalid_argument("expected realm factory and CLI argument array");
        bool array_bool{};
        check(napi_is_array(env_ptr, args[1], &array_bool));
        if (!array_bool)
            throw std::invalid_argument("expected CLI argument array");
        std::uint32_t length{};
        check(napi_get_array_length(env_ptr, args[1], &length));
        if (length > 1024)
            throw std::invalid_argument("too many CLI arguments");
        std::vector<std::string> storage{"lo6rs_alife_node"};
        for (std::uint32_t i = 0; i < length; ++i) {
            napi_value v_ptr{};
            std::size_t bytes{};
            check(napi_get_element(env_ptr, args[1], i, &v_ptr));
            check(napi_get_value_string_utf8(env_ptr, v_ptr, nullptr, 0, &bytes));
            std::string text(bytes + 1, '\0');
            check(napi_get_value_string_utf8(env_ptr, v_ptr, text.data(), text.size(), &bytes));
            text.resize(bytes);
            if (text.find('\0') != std::string::npos)
                throw std::invalid_argument("NUL in CLI argument");
            storage.push_back(std::move(text));
        }
        std::vector<char*> argv;
        for (auto& s : storage)
            argv.push_back(s.data());
        argv.push_back(nullptr);
        alife::g_pCommandEnv = env_ptr;
        alife::g_pRealmFactory = args[0];
        struct CReset {
            ~CReset() {
                alife::g_pCommandEnv = nullptr;
                alife::g_pRealmFactory = nullptr;
            }
        } reset;
        int code = alife_main(static_cast<int>(storage.size()), argv.data());
        napi_value result_ptr{};
        check(napi_create_int32(env_ptr, code, &result_ptr));
        return result_ptr;
    } catch (const std::exception& e) {
        napi_throw_error(env_ptr, nullptr, e.what());
    } catch (...) {
        napi_throw_error(env_ptr, nullptr, "native ALife exception");
    }
    return nullptr;
}
} // namespace
NAPI_MODULE_INIT() {
    napi_value fn_ptr{};
    if (napi_create_function(env, "run", NAPI_AUTO_LENGTH, run, nullptr, &fn_ptr) != napi_ok ||
        napi_set_named_property(env, exports, "run", fn_ptr) != napi_ok)
        return nullptr;
    return exports;
}
