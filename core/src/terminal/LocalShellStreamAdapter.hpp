#pragma once

#include "cbdos/terminal_stream.hpp"
#include "cbdos/shell.hpp"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <pthread.h>
#include <string>
#include <vector>

namespace cbdos {
namespace terminal {

class LocalShellStreamAdapter : public ITerminalStream {
public:
    using LineInterceptor = std::function<bool(const std::string& trimmedLine)>;

    LocalShellStreamAdapter();
    ~LocalShellStreamAdapter() override;

    StreamType getType() const override { return StreamType::LocalShell; }
    const char* getTypeName() const override { return "Local Shell"; }

    bool open();
    size_t write(const uint8_t* data, size_t len) override;
    size_t read(uint8_t* buffer, size_t maxLen) override;
    size_t available() override;
    bool isConnected() const override;
    void close() override;

    void setLineInterceptor(LineInterceptor cb);

private:
    static constexpr size_t MAX_FIFO_SIZE = 16384;
    static constexpr size_t WORKER_STACK_SIZE = 8192;

    static void* workerEntry(void* arg);
    void workerLoop();

    void pushOutput(const std::string& text);
    void emitPrompt();
    void processByte(uint8_t b);
    void handleTabComplete();
    void navigateHistory(int dir);

    cbdos::shell::ShellSession m_session;

    std::mutex m_fifoMutex;
    std::vector<uint8_t> m_rxFifo;

    std::mutex m_cmdMutex;
    std::condition_variable m_cv;
    std::deque<std::string> m_cmdQueue;

    std::mutex m_interceptorMutex;
    LineInterceptor m_interceptor;

    std::mutex m_lineMutex;
    std::string m_lineBuf;
    int m_historyIdx = -1;
    uint8_t m_escState = 0; // 0=normal, 1=ESC, 2=CSI
    bool m_lastWasCR = false;

    pthread_t m_worker{};
    bool m_workerStarted = false;
    std::atomic<bool> m_open{false};
    std::atomic<bool> m_stopWorker{false};
    std::atomic<bool> m_runningCmd{false};
    std::atomic<bool> m_abortRequested{false};
};

} // namespace terminal
} // namespace cbdos
