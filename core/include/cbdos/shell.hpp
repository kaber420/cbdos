#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace cbdos {
namespace shell {

static constexpr size_t MAX_LINE_LENGTH = 512;
static constexpr uint8_t MAX_SCRIPT_DEPTH = 4;
static constexpr size_t MAX_HISTORY = 32;

#if defined(CONFIG_IDF_TARGET_ESP32P4) || defined(__riscv)
static constexpr size_t MAX_PIPE_BUFFER_BYTES = 32768;
#else
static constexpr size_t MAX_PIPE_BUFFER_BYTES = 8192;
#endif

using OutputWriter = std::function<void(const std::string& chunk)>;
using AbortCheck = std::function<bool()>;
using LegacyCliFallback = std::function<bool(const std::string& line, const OutputWriter& out, const AbortCheck& abort)>;
using LegacyHelpProvider = std::function<std::string()>;

class ShellSession {
public:
    std::string cwd = "/sdcard";
    std::unordered_map<std::string, std::string> env;
    int lastExitCode = 0;
    std::vector<std::string> history;
    uint8_t scriptDepth = 0;

    void pushHistory(const std::string& line);
    std::string getEnv(const std::string& key, const std::string& defaultVal = "") const;
    void setEnv(const std::string& key, const std::string& value);
    void unsetEnv(const std::string& key);
    std::string resolvePath(const std::string& inputPath) const;
};

struct ShellContext {
    OutputWriter writeOut;
    OutputWriter writeErr;
    AbortCheck isAborted;
    ShellSession* session = nullptr;
    std::string stdinData;
    int exitCode = 0;

    void print(const std::string& s) {
        if (writeOut) writeOut(s);
    }

    void error(const std::string& s) {
        if (writeErr) writeErr(s);
        else if (writeOut) writeOut(s);
    }
};

using ShellHandler = std::function<int(const std::vector<std::string>& argv, ShellContext& ctx)>;

struct ShellCommand {
    std::string name;
    std::string summary;
    std::string usage;
    ShellHandler handler;
};

enum class RedirectMode {
    None,
    Truncate,
    Append
};

enum class ChainOp {
    None,
    Semicolon,
    And
};

struct ParsedSimpleCommand {
    std::vector<std::string> argv;
    std::string rawText;
    RedirectMode redirect = RedirectMode::None;
    std::string redirectPath;
};

struct ParsedPipeline {
    std::vector<ParsedSimpleCommand> commands;
    ChainOp nextOp = ChainOp::None;
};

bool parseShellLine(const std::string& line,
                    const ShellSession& session,
                    std::vector<ParsedPipeline>& outPipelines,
                    std::string& outError);

class ShellEngine {
public:
    static ShellEngine& getInstance();

    void init();
    ShellSession& getDefaultSession();
    void registerCommand(const ShellCommand& cmd);
    const std::vector<ShellCommand>& getCommands() const;

    int executeLine(ShellSession& session, const std::string& line, ShellContext& ctx);
    int executeScriptFile(ShellSession& session, const std::string& path, ShellContext& ctx);

    void setLegacyCliFallback(LegacyCliFallback fn);
    void setLegacyHelpProvider(LegacyHelpProvider fn);

private:
    ShellEngine() = default;
    void registerBuiltins();
    const ShellCommand* findCommand(const std::string& name) const;
    int runSimpleCommand(ShellSession& session,
                         const ParsedSimpleCommand& cmd,
                         ShellContext& ctx);

    std::vector<ShellCommand> m_commands;
    ShellSession m_defaultSession;
    LegacyCliFallback m_legacyFallback;
    LegacyHelpProvider m_legacyHelpProvider;
    bool m_initialized = false;
};

} // namespace shell
} // namespace cbdos
