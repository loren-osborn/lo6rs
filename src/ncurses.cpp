#include <lo6rs/backends/ncurses.hpp>
#ifdef LO6RS_NCURSES_DEBIAN_ABI
// Narrow ncursesw 6 public function ABI, tested on Debian Linux. Normal builds
// include the development header instead, including on macOS.
extern "C" {
struct _win_st;
using WINDOW = _win_st;
WINDOW* initscr();
int endwin();
int werase(WINDOW*);
int wmove(WINDOW*, int, int);
int waddnstr(WINDOW*, const char*, int);
int wrefresh(WINDOW*);
int wgetnstr(WINDOW*, char*, int);
int getmaxx(const WINDOW*);
int getmaxy(const WINDOW*);
int echo();
int noecho();
}
#else
#include <curses.h>
#endif
namespace lo6rs::editor {
std::optional<std::string> CNcursesBackend::prompt(const CProperty& p, std::string_view current) {
    return promptText(p.name().m_human, current);
}
std::optional<std::string> CNcursesBackend::promptInferred(const CReflectedPropertyView& property,
                                                           std::string_view current) {
    return promptText(property.name().m_human, current);
}
std::optional<std::string> CNcursesBackend::promptText(std::string_view label,
                                                       std::string_view current) {
    auto* window_ptr = static_cast<WINDOW*>(m_pActiveWindow);
    if (!window_ptr)
        return std::nullopt;
    werase(window_ptr);
    std::string heading = std::string(label) + " [" + std::string(current) + "]:";
    for (char& ch : heading)
        if (static_cast<unsigned char>(ch) < 32 || ch == 127)
            ch = ' ';
    wmove(window_ptr, 0, 0);
    waddnstr(window_ptr, heading.c_str(), getmaxx(window_ptr) - 1);
    wmove(window_ptr, 1, 0);
    wrefresh(window_ptr);
    std::array<char, 4096> buffer{};
    echo();
    int result = wgetnstr(window_ptr, buffer.data(), static_cast<int>(buffer.size() - 1));
    noecho();
    if (result == -1)
        return std::nullopt;
    return std::string(buffer.data());
}
void CNcursesBackend::present(CSession& s) {
    auto window_ptr = initscr();
    if (!window_ptr)
        throw std::runtime_error("cannot initialize terminal");
    m_pActiveWindow = window_ptr;
    struct CEnd {
        void*& m_window;
        ~CEnd() {
            m_window = nullptr;
            endwin();
        }
    } end{m_pActiveWindow};
    CCommandModel model(s, this);
    std::string status;
    std::size_t offset = 0;
    for (;;) {
        werase(window_ptr);
        int height = getmaxy(window_ptr), width = getmaxx(window_ptr);
        if (height < 4 || width < 12)
            throw std::runtime_error("terminal too small");
        auto rows = model.rows();
        if (offset >= rows.size())
            offset = 0;
        auto line = [&](int y, std::string_view text) {
            if (y < 0 || y >= height)
                return;
            std::string safe(text);
            for (char& ch : safe)
                if (static_cast<unsigned char>(ch) < 32 || ch == 127)
                    ch = ' ';
            wmove(window_ptr, y, 0);
            waddnstr(window_ptr, safe.c_str(), width - 1);
        };
        for (int y = 0; y < height - 3 && offset + static_cast<std::size_t>(y) < rows.size(); ++y)
            line(y, rows[offset + static_cast<std::size_t>(y)]);
        line(height - 3, status);
        line(height - 2,
             "set / edit / follow / select / create / call / undo / redo / next / prev / quit");
        line(height - 1, "Command> ");
        wmove(window_ptr, height - 1, 9);
        wrefresh(window_ptr);
        std::array<char, 4096> input{};
        echo();
        int result = wgetnstr(window_ptr, input.data(), static_cast<int>(input.size() - 1));
        noecho();
        if (result == -1)
            return;
        std::string_view cmd(input.data());
        if (cmd == "next") {
            offset = std::min(offset + static_cast<std::size_t>(height - 3), rows.size() - 1);
            continue;
        }
        if (cmd == "prev") {
            auto page = static_cast<std::size_t>(height - 3);
            offset = offset > page ? offset - page : 0;
            continue;
        }
        auto response = model.execute(cmd);
        if (!response.m_bKeepOpen)
            return;
        status = std::move(response.m_message);
        offset = 0;
    }
}
} // namespace lo6rs::editor
