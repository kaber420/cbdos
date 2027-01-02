#include "LocalShellStreamAdapter.hpp"
#include "cbdos/system_cli.hpp"

#include <algorithm>
#include <cctype>

namespace cbdos {
namespace terminal {

namespace {

static std::string trimLine(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

static std::string toCrlf(const std::string& text) {
    std::string out;
    out.reserve(text.size() + 16);
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\n' && (i == 0 || text[i - 1] != '\r')) {
            out.push_back('\r');
        }
        out.push_back(text[i]);
    }
    return out;
}

} // namespace

LocalShellStreamAdapter::LocalShellStreamAdapter() {
    m_rxFifo.reserve(1024);
}

LocalShellStreamAdapter::~LocalShellStreamAdapter() {
    close();
}

void LocalShellStreamAdapter::setLineInterceptor(LineInterceptor cb) {
    std::lock_guard<std::mutex> lock(m_interceptorMutex);
    m_interceptor = std::move(cb);
}

bool LocalShellStreamAdapter::open() {
    if (m_open.load()) return true;

    cbdos::cli::init();
    cbdos::shell::ShellEngine::getInstance().init();

    m_stopWorker.store(false);
    m_runningCmd.store(false);
    m_abortRequested.store(false);
    m_open.store(true);

    {
        std::lock_guard<std::mutex> lock(m_lineMutex);
        m_lineBuf.clear();
        m_historyIdx = -1;
        m_escState = 0;
        m_lastWasCR = false;
    }

    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, WORKER_STACK_SIZE);
    int rc = pthread_create(&m_worker, &attr, workerEntry, this);
    pthread_attr_destroy(&attr);

    if (rc != 0) {
        m_open.store(false);
        if (m_onStateChanged) {
            m_onStateChanged(StreamState::Error, "No se pudo crear tarea de Shell local");
        }
        return false;
    }
    m_workerStarted = true;

    if (m_onStateChanged) {
        m_onStateChanged(StreamState::Connected, "Shell local activa");
    }

    pushOutput("\x1b[1;36mCyBerDeck OS Shell\x1b[0m - escribe 'help' para comandos.\r\n");
    emitPrompt();
    return true;
}

void LocalShellStreamAdapter::close() {
    if (!m_open.load() && !m_workerStarted) return;

    m_abortRequested.store(true);
    m_stopWorker.store(true);
    m_open.store(false);
    m_cv.notify_all();

    if (m_workerStarted) {
        pthread_join(m_worker, nullptr);
        m_workerStarted = false;
    }

    {
        std::lock_guard<std::mutex> lock(m_cmdMutex);
        m_cmdQueue.clear();
    }
    {
        std::lock_guard<std::mutex> lock(m_fifoMutex);
        m_rxFifo.clear();
    }

    if (m_onStateChanged) {
        m_onStateChanged(StreamState::Disconnected, "Shell local cerrada");
    }
}

bool LocalShellStreamAdapter::isConnected() const {
    return m_open.load();
}

size_t LocalShellStreamAdapter::available() {
    std::lock_guard<std::mutex> lock(m_fifoMutex);
    return m_rxFifo.size();
}

size_t LocalShellStreamAdapter::read(uint8_t* buffer, size_t maxLen) {
    if (!buffer || maxLen == 0) return 0;

    std::lock_guard<std::mutex> lock(m_fifoMutex);
    if (m_rxFifo.empty()) return 0;

    size_t toCopy = std::min(maxLen, m_rxFifo.size());
    std::copy(m_rxFifo.begin(), m_rxFifo.begin() + toCopy, buffer);
    m_rxFifo.erase(m_rxFifo.begin(), m_rxFifo.begin() + toCopy);
    return toCopy;
}

void LocalShellStreamAdapter::pushOutput(const std::string& text) {
    if (text.empty()) return;
    std::string crlf = toCrlf(text);

    DataAvailableCallback cb;
    {
        std::lock_guard<std::mutex> lock(m_fifoMutex);
        if (m_rxFifo.size() + crlf.size() > MAX_FIFO_SIZE) {
            size_t drop = (m_rxFifo.size() + crlf.size()) - MAX_FIFO_SIZE;
            if (drop >= m_rxFifo.size()) {
                m_rxFifo.clear();
            } else {
                m_rxFifo.erase(m_rxFifo.begin(), m_rxFifo.begin() + drop);
            }
        }
        size_t toInsert = std::min(crlf.size(), MAX_FIFO_SIZE);
        m_rxFifo.insert(m_rxFifo.end(), crlf.data(), crlf.data() + toInsert);
        cb = m_onDataAvailable;
    }

    if (cb) {
        cb();
    }
}

void LocalShellStreamAdapter::emitPrompt() {
    std::string cwdCopy;
    {
        std::lock_guard<std::mutex> lock(m_lineMutex);
        cwdCopy = m_session.cwd;
    }
    pushOutput("\x1b[32mcbdos\x1b[0m:\x1b[36m" + cwdCopy + "\x1b[0m$ ");
}

void LocalShellStreamAdapter::handleTabComplete() {
    if (m_runningCmd.load()) return;

    std::string prefix;
    {
        std::lock_guard<std::mutex> lock(m_lineMutex);
        if (m_lineBuf.empty() || m_lineBuf.find(' ') != std::string::npos) return;
        prefix = m_lineBuf;
    }

    const auto& cmds = cbdos::shell::ShellEngine::getInstance().getCommands();
    std::vector<std::string> matches;
    for (const auto& cmd : cmds) {
        if (cmd.name.rfind(prefix, 0) == 0) {
            matches.push_back(cmd.name);
        }
    }

    if (matches.empty()) return;

    if (matches.size() == 1) {
        std::string completion = matches[0].substr(prefix.size()) + " ";
        {
            std::lock_guard<std::mutex> lock(m_lineMutex);
            if (m_lineBuf.size() + completion.size() <= cbdos::shell::MAX_LINE_LENGTH) {
                m_lineBuf += completion;
            }
        }
        pushOutput(completion);
        return;
    }

    std::string list = "\r\n";
    for (const auto& m : matches) {
        list += m + "  ";
    }
    list += "\r\n";
    pushOutput(list);
    emitPrompt();
    std::string current;
    {
        std::lock_guard<std::mutex> lock(m_lineMutex);
        current = m_lineBuf;
    }
    pushOutput(current);
}

void LocalShellStreamAdapter::navigateHistory(int dir) {
    if (m_runningCmd.load()) return;

    std::string redraw;
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(m_lineMutex);
        const int histSize = static_cast<int>(m_session.history.size());
        if (histSize == 0) return;

        if (dir < 0) { // Up
            if (m_historyIdx < 0) {
                m_historyIdx = histSize - 1;
            } else if (m_historyIdx > 0) {
                --m_historyIdx;
            }
            m_lineBuf = m_session.history[static_cast<size_t>(m_historyIdx)];
            changed = true;
        } else { // Down
            if (m_historyIdx < 0) return;
            if (m_historyIdx + 1 < histSize) {
                ++m_historyIdx;
                m_lineBuf = m_session.history[static_cast<size_t>(m_historyIdx)];
            } else {
                m_historyIdx = -1;
                m_lineBuf.clear();
            }
            changed = true;
        }
        redraw = "\r\x1b[K\x1b[32mcbdos\x1b[0m:\x1b[36m" + m_session.cwd + "\x1b[0m$ " + m_lineBuf;
    }

    if (changed) {
        pushOutput(redraw);
    }
}

void LocalShellStreamAdapter::processByte(uint8_t b) {
    // Secuencias ANSI de flechas (\x1B[A / \x1B[B)
    if (m_escState == 1) {
        m_escState = (b == '[') ? 2 : 0;
        return;
    }
    if (m_escState == 2) {
        m_escState = 0;
        if (b == 'A') {
            navigateHistory(-1);
        } else if (b == 'B') {
            navigateHistory(1);
        }
        return;
    }
    if (b == 0x1B) {
        m_escState = 1;
        return;
    }

    // Ctrl+C
    if (b == 0x03) {
        m_lastWasCR = false;
        if (m_runningCmd.load()) {
            m_abortRequested.store(true);
            pushOutput("^C\r\n");
        } else {
            {
                std::lock_guard<std::mutex> lock(m_lineMutex);
                m_lineBuf.clear();
                m_historyIdx = -1;
            }
            pushOutput("^C\r\n");
            emitPrompt();
        }
        return;
    }

    // Ctrl+L (limpiar pantalla)
    if (b == 0x0C) {
        m_lastWasCR = false;
        if (!m_runningCmd.load()) {
            std::string redraw;
            {
                std::lock_guard<std::mutex> lock(m_lineMutex);
                redraw = "\x1b[2J\x1b[H\x1b[32mcbdos\x1b[0m:\x1b[36m" + m_session.cwd + "\x1b[0m$ " + m_lineBuf;
            }
            pushOutput(redraw);
        }
        return;
    }

    // Tab (autocompletar)
    if (b == '\t') {
        m_lastWasCR = false;
        handleTabComplete();
        return;
    }

    // Backspace / DEL
    if (b == 0x08 || b == 0x7F) {
        m_lastWasCR = false;
        if (!m_runningCmd.load()) {
            bool popped = false;
            {
                std::lock_guard<std::mutex> lock(m_lineMutex);
                if (!m_lineBuf.empty()) {
                    m_lineBuf.pop_back();
                    popped = true;
                }
            }
            if (popped) {
                pushOutput("\b \b");
            }
        }
        return;
    }

    // Enter (\r o \n)
    if (b == '\r' || b == '\n') {
        if (b == '\n' && m_lastWasCR) {
            m_lastWasCR = false;
            return;
        }
        m_lastWasCR = (b == '\r');

        std::string submitted;
        {
            std::lock_guard<std::mutex> lock(m_lineMutex);
            submitted = std::move(m_lineBuf);
            m_lineBuf.clear();
            m_historyIdx = -1;
        }
        pushOutput("\r\n");

        {
            std::lock_guard<std::mutex> lock(m_cmdMutex);
            m_cmdQueue.push_back(std::move(submitted));
        }
        m_cv.notify_one();
        return;
    }

    m_lastWasCR = false;

    // Caracteres imprimibles / UTF-8
    if (b >= 0x20) {
        bool appended = false;
        {
            std::lock_guard<std::mutex> lock(m_lineMutex);
            if (m_lineBuf.size() < cbdos::shell::MAX_LINE_LENGTH) {
                m_lineBuf.push_back(static_cast<char>(b));
                appended = true;
            }
        }
        if (appended && !m_runningCmd.load()) {
            std::string ch(1, static_cast<char>(b));
            pushOutput(ch);
        }
    }
}

size_t LocalShellStreamAdapter::write(const uint8_t* data, size_t len) {
    if (!data || len == 0 || !m_open.load()) return 0;
    for (size_t i = 0; i < len; ++i) {
        processByte(data[i]);
    }
    return len;
}

void* LocalShellStreamAdapter::workerEntry(void* arg) {
    static_cast<LocalShellStreamAdapter*>(arg)->workerLoop();
    return nullptr;
}

void LocalShellStreamAdapter::workerLoop() {
    while (true) {
        std::string line;
        {
            std::unique_lock<std::mutex> lock(m_cmdMutex);
            m_cv.wait(lock, [this]() {
                return m_stopWorker.load() || !m_cmdQueue.empty();
            });
            if (m_stopWorker.load()) break;
            line = std::move(m_cmdQueue.front());
            m_cmdQueue.pop_front();
        }

        std::string trimmed = trimLine(line);
        if (trimmed.empty()) {
            emitPrompt();
            continue;
        }

        bool intercepted = false;
        {
            LineInterceptor cb;
            {
                std::lock_guard<std::mutex> lock(m_interceptorMutex);
                cb = m_interceptor;
            }
            if (cb) {
                intercepted = cb(trimmed);
            }
        }

        if (intercepted) {
            emitPrompt();
            continue;
        }

        m_abortRequested.store(false);
        m_runningCmd.store(true);

        cbdos::shell::ShellContext ctx;
        ctx.writeOut = [this](const std::string& chunk) { pushOutput(chunk); };
        ctx.writeErr = ctx.writeOut;
        ctx.isAborted = [this]() { return m_abortRequested.load() || m_stopWorker.load(); };

        cbdos::shell::ShellEngine::getInstance().executeLine(m_session, line, ctx);

        m_runningCmd.store(false);

        if (!m_stopWorker.load()) {
            emitPrompt();
        }
    }
}

} // namespace terminal
} // namespace cbdos
