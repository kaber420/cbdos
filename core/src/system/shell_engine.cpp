#include "cbdos/shell.hpp"
#include "cbdos/storage.hpp"
#include "LuaEngine.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace cbdos {
namespace shell {

namespace {

struct ScriptDepthGuard {
    uint8_t& depth;
    explicit ScriptDepthGuard(uint8_t& d) : depth(d) { ++depth; }
    ~ScriptDepthGuard() {
        if (depth > 0) --depth;
    }
};

static std::string joinArgs(const std::vector<std::string>& argv, size_t fromIdx) {
    std::string out;
    for (size_t i = fromIdx; i < argv.size(); ++i) {
        if (i > fromIdx) out.push_back(' ');
        out += argv[i];
    }
    return out;
}

static bool endsWith(const std::string& s, const std::string& suffix) {
    if (s.size() < suffix.size()) return false;
    return s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

static bool isDirectoryPath(const std::string& path) {
    if (path == "/" || path == "/sdcard" || path == "/flash") {
        return true;
    }
    size_t slash = path.find_last_of('/');
    if (slash == std::string::npos) return false;

    std::string parent = (slash == 0) ? "/" : path.substr(0, slash);
    std::string base = path.substr(slash + 1);
    if (base.empty()) return true;

    std::vector<cbdos::storage::FileEntry> entries = cbdos::storage::listDir(parent.c_str(), false);
    for (const auto& entry : entries) {
        if (entry.name == base) {
            return entry.isDirectory;
        }
    }
    return false;
}

static std::string reconstructLegacyLine(const std::vector<std::string>& argv) {
    if (argv.empty()) return "";
    std::string out = argv[0];
    for (size_t i = 1; i < argv.size(); ++i) {
        out.push_back(' ');
        out += argv[i];
    }
    return out;
}

} // namespace

ShellEngine& ShellEngine::getInstance() {
    static ShellEngine s_instance;
    return s_instance;
}

void ShellEngine::init() {
    if (m_initialized) return;
    m_initialized = true;
    registerBuiltins();
}

ShellSession& ShellEngine::getDefaultSession() {
    return m_defaultSession;
}

void ShellEngine::registerCommand(const ShellCommand& cmd) {
    if (cmd.name.empty() || !cmd.handler) return;
    for (auto& existing : m_commands) {
        if (existing.name == cmd.name) {
            existing = cmd;
            return;
        }
    }
    m_commands.push_back(cmd);
}

const std::vector<ShellCommand>& ShellEngine::getCommands() const {
    return m_commands;
}

void ShellEngine::setLegacyCliFallback(LegacyCliFallback fn) {
    m_legacyFallback = std::move(fn);
}

void ShellEngine::setLegacyHelpProvider(LegacyHelpProvider fn) {
    m_legacyHelpProvider = std::move(fn);
}

const ShellCommand* ShellEngine::findCommand(const std::string& name) const {
    for (const auto& cmd : m_commands) {
        if (cmd.name == name) {
            return &cmd;
        }
    }
    return nullptr;
}

void ShellEngine::registerBuiltins() {
    auto helpHandler = [this](const std::vector<std::string>& argv, ShellContext& ctx) -> int {
        if (argv.size() >= 2) {
            const ShellCommand* cmd = findCommand(argv[1]);
            if (cmd) {
                std::string msg = cmd->name + " - " + cmd->summary + "\n";
                if (!cmd->usage.empty()) {
                    msg += "Uso: " + cmd->usage + "\n";
                }
                ctx.print(msg);
                return 0;
            }
            ctx.error("[SHELL] Comando built-in no encontrado: " + argv[1] + "\n");
            return 1;
        }

        std::string out = "=== Shell CyBerDeck OS (built-ins) ===\n";
        for (const auto& cmd : m_commands) {
            if (cmd.name == "?" || cmd.name == "source") continue;
            char lineBuf[160];
            std::snprintf(lineBuf, sizeof(lineBuf), "  %-18s %s\n", cmd.name.c_str(), cmd.summary.c_str());
            out += lineBuf;
        }
        out += "Sintaxis: comillas ' \" | $VAR $? | ; && | > >> | # comentario\n";

        if (m_legacyHelpProvider) {
            std::string legacy = m_legacyHelpProvider();
            if (!legacy.empty()) {
                out += "\n" + legacy;
                if (out.back() != '\n') out.push_back('\n');
            }
        }
        ctx.print(out);
        return 0;
    };

    registerCommand({"help", "Mostrar ayuda de comandos", "help [comando]", helpHandler});
    registerCommand({"?", "Alias de help", "? [comando]", helpHandler});

    registerCommand({"clear", "Limpiar pantalla de la terminal (ANSI)", "clear",
        [](const std::vector<std::string>&, ShellContext& ctx) -> int {
            ctx.print("\x1b[2J\x1b[H");
            return 0;
        }
    });

    registerCommand({"pwd", "Mostrar directorio de trabajo actual", "pwd",
        [](const std::vector<std::string>&, ShellContext& ctx) -> int {
            if (!ctx.session) return 1;
            ctx.print(ctx.session->cwd + "\n");
            return 0;
        }
    });

    registerCommand({"cd", "Cambiar directorio de trabajo", "cd [ruta]",
        [](const std::vector<std::string>& argv, ShellContext& ctx) -> int {
            if (!ctx.session) return 1;
            std::string target = (argv.size() >= 2) ? ctx.session->resolvePath(argv[1]) : "/sdcard";
            if (!isDirectoryPath(target)) {
                ctx.error("[cd] No existe el directorio: " + target + "\n");
                return 1;
            }
            ctx.session->cwd = target;
            return 0;
        }
    });

    registerCommand({"ls", "Listar archivos y directorios", "ls [ruta]",
        [](const std::vector<std::string>& argv, ShellContext& ctx) -> int {
            if (!ctx.session) return 1;
            std::string target = (argv.size() >= 2) ? ctx.session->resolvePath(argv[1]) : ctx.session->cwd;
            std::vector<cbdos::storage::FileEntry> entries = cbdos::storage::listDir(target.c_str(), false);

            if (entries.empty()) {
                if (target.rfind("/sdcard", 0) == 0 && !cbdos::storage::isSdMounted()) {
                    ctx.error("[ls] SD no montada.\n");
                    return 1;
                }
                if (target.rfind("/flash", 0) == 0 && !cbdos::storage::isFlashMounted()) {
                    ctx.error("[ls] Flash interna no montada.\n");
                    return 1;
                }
                ctx.print("(vacio)\n");
                return 0;
            }

            std::string out;
            for (const auto& entry : entries) {
                char buf[192];
                if (entry.isDirectory) {
                    std::snprintf(buf, sizeof(buf), "[DIR]  %s/\n", entry.name.c_str());
                } else {
                    std::snprintf(buf, sizeof(buf), "%6u %s\n",
                                  static_cast<unsigned>(entry.size), entry.name.c_str());
                }
                out += buf;
            }
            ctx.print(out);
            return 0;
        }
    });

    registerCommand({"cat", "Mostrar contenido de archivo(s) o pipe", "cat [archivo...]",
        [](const std::vector<std::string>& argv, ShellContext& ctx) -> int {
            if (argv.size() < 2) {
                if (!ctx.stdinData.empty()) {
                    ctx.print(ctx.stdinData);
                    return 0;
                }
                ctx.error("[cat] Uso: cat <archivo> [...]\n");
                return 1;
            }
            if (!ctx.session) return 1;

            int rc = 0;
            for (size_t i = 1; i < argv.size(); ++i) {
                std::string path = ctx.session->resolvePath(argv[i]);
                if (!cbdos::storage::fileExists(path.c_str())) {
                    ctx.error("[cat] Archivo no encontrado: " + path + "\n");
                    rc = 1;
                    continue;
                }
                std::string content = cbdos::storage::readFile(path.c_str());
                ctx.print(content);
            }
            return rc;
        }
    });

    registerCommand({"echo", "Imprimir texto en salida estandar", "echo [-n] [texto...]",
        [](const std::vector<std::string>& argv, ShellContext& ctx) -> int {
            size_t start = 1;
            bool newline = true;
            if (argv.size() >= 2 && argv[1] == "-n") {
                newline = false;
                start = 2;
            }
            std::string out = joinArgs(argv, start);
            if (newline) out.push_back('\n');
            ctx.print(out);
            return 0;
        }
    });

    registerCommand({"mkdir", "Crear directorio", "mkdir <ruta>",
        [](const std::vector<std::string>& argv, ShellContext& ctx) -> int {
            if (!ctx.session || argv.size() < 2) {
                ctx.error("[mkdir] Uso: mkdir <ruta>\n");
                return 1;
            }
            std::string path = ctx.session->resolvePath(argv[1]);
            if (!cbdos::storage::makeDir(path.c_str())) {
                ctx.error("[mkdir] No se pudo crear: " + path + "\n");
                return 1;
            }
            return 0;
        }
    });

    registerCommand({"rm", "Eliminar archivo", "rm <archivo>",
        [](const std::vector<std::string>& argv, ShellContext& ctx) -> int {
            if (!ctx.session || argv.size() < 2) {
                ctx.error("[rm] Uso: rm <archivo>\n");
                return 1;
            }
            std::string path = ctx.session->resolvePath(argv[1]);
            if (!cbdos::storage::fileExists(path.c_str())) {
                ctx.error("[rm] No encontrado: " + path + "\n");
                return 1;
            }
            if (!cbdos::storage::deleteFile(path.c_str())) {
                ctx.error("[rm] No se pudo eliminar: " + path + "\n");
                return 1;
            }
            return 0;
        }
    });

    registerCommand({"cp", "Copiar archivo", "cp <origen> <destino>",
        [](const std::vector<std::string>& argv, ShellContext& ctx) -> int {
            if (!ctx.session || argv.size() < 3) {
                ctx.error("[cp] Uso: cp <origen> <destino>\n");
                return 1;
            }
            std::string src = ctx.session->resolvePath(argv[1]);
            std::string dst = ctx.session->resolvePath(argv[2]);
            if (!cbdos::storage::fileExists(src.c_str())) {
                ctx.error("[cp] Origen no encontrado: " + src + "\n");
                return 1;
            }
            if (!cbdos::storage::copyFile(src.c_str(), dst.c_str())) {
                ctx.error("[cp] Error copiando " + src + " -> " + dst + "\n");
                return 1;
            }
            return 0;
        }
    });

    auto printEnvFn = [](ShellContext& ctx) -> int {
        if (!ctx.session) return 1;
        std::vector<std::string> keys;
        keys.reserve(ctx.session->env.size());
        for (const auto& kv : ctx.session->env) {
            keys.push_back(kv.first);
        }
        std::sort(keys.begin(), keys.end());
        std::string out;
        for (const auto& k : keys) {
            out += k + "=" + ctx.session->env[k] + "\n";
        }
        ctx.print(out);
        return 0;
    };

    registerCommand({"env", "Listar variables de entorno de la sesion", "env",
        [printEnvFn](const std::vector<std::string>&, ShellContext& ctx) -> int {
            return printEnvFn(ctx);
        }
    });

    registerCommand({"set", "Definir variable de sesion", "set [KEY=VALUE | KEY VALUE]",
        [printEnvFn](const std::vector<std::string>& argv, ShellContext& ctx) -> int {
            if (!ctx.session) return 1;
            if (argv.size() < 2) {
                return printEnvFn(ctx);
            }
            size_t eq = argv[1].find('=');
            if (eq != std::string::npos) {
                std::string key = argv[1].substr(0, eq);
                std::string val = argv[1].substr(eq + 1);
                if (argv.size() > 2) {
                    val += " " + joinArgs(argv, 2);
                }
                if (key.empty()) {
                    ctx.error("[set] Nombre de variable vacio.\n");
                    return 1;
                }
                ctx.session->setEnv(key, val);
                return 0;
            }
            if (argv.size() >= 3) {
                ctx.session->setEnv(argv[1], joinArgs(argv, 2));
                return 0;
            }
            ctx.error("[set] Uso: set KEY=VALUE o set KEY VALUE\n");
            return 1;
        }
    });

    registerCommand({"unset", "Eliminar variable de sesion", "unset <KEY>",
        [](const std::vector<std::string>& argv, ShellContext& ctx) -> int {
            if (!ctx.session || argv.size() < 2) {
                ctx.error("[unset] Uso: unset <KEY>\n");
                return 1;
            }
            ctx.session->unsetEnv(argv[1]);
            return 0;
        }
    });

    registerCommand({"history", "Mostrar historial de comandos", "history",
        [](const std::vector<std::string>&, ShellContext& ctx) -> int {
            if (!ctx.session) return 1;
            std::string out;
            for (size_t i = 0; i < ctx.session->history.size(); ++i) {
                char buf[32];
                std::snprintf(buf, sizeof(buf), "%3u  ", static_cast<unsigned>(i + 1));
                out += buf;
                out += ctx.session->history[i];
                out.push_back('\n');
            }
            ctx.print(out);
            return 0;
        }
    });

    auto runScriptHandler = [this](const std::vector<std::string>& argv, ShellContext& ctx) -> int {
        if (!ctx.session || argv.size() < 2) {
            ctx.error("[run] Uso: run <script.sh>\n");
            return 1;
        }
        return executeScriptFile(*ctx.session, argv[1], ctx);
    };
    registerCommand({"run", "Ejecutar script de shell (.sh / .cbdsh)", "run <archivo>", runScriptHandler});
    registerCommand({"source", "Alias de run", "source <archivo>", runScriptHandler});

    registerCommand({"lua", "Ejecutar expresion o archivo Lua", "lua <codigo> | lua -f <archivo.lua>",
        [](const std::vector<std::string>& argv, ShellContext& ctx) -> int {
            if (argv.size() < 2) {
                ctx.error("[LUA] Uso: lua <codigo> | lua -f <archivo.lua>\n");
                return 1;
            }
            auto& engine = ::LuaEngine::getInstance();
            engine.setPrintCallback([&ctx](const std::string& text) {
                ctx.print(text + "\n");
            });

            std::string outRes;
            bool ok = false;

            if (argv[1] == "-f") {
                if (argv.size() < 3 || !ctx.session) {
                    engine.setPrintCallback(nullptr);
                    ctx.error("[LUA] Uso: lua -f <archivo.lua>\n");
                    return 1;
                }
                std::string path = ctx.session->resolvePath(argv[2]);
                if (!cbdos::storage::fileExists(path.c_str())) {
                    engine.setPrintCallback(nullptr);
                    ctx.error("[LUA] Archivo no encontrado: " + path + "\n");
                    return 1;
                }
                ok = engine.executeFile(path, &outRes);
            } else if (argv.size() == 2 && endsWith(argv[1], ".lua") && ctx.session) {
                std::string path = ctx.session->resolvePath(argv[1]);
                if (cbdos::storage::fileExists(path.c_str())) {
                    ok = engine.executeFile(path, &outRes);
                } else {
                    ok = engine.executeString(argv[1], &outRes);
                }
            } else {
                std::string code = joinArgs(argv, 1);
                ok = engine.executeString(code, &outRes);
            }

            engine.setPrintCallback(nullptr);

            if (ok) {
                if (!outRes.empty()) {
                    ctx.print("[LUA_OUT] " + outRes + "\n");
                }
                return 0;
            }
            ctx.error("[LUA_ERR] " + engine.getLastError() + "\n");
            return 1;
        }
    });
}

int ShellEngine::runSimpleCommand(ShellSession& session,
                                  const ParsedSimpleCommand& cmd,
                                  ShellContext& ctx) {
    if (cmd.argv.empty()) return 0;

    ctx.session = &session;

    // Soporte para prefijo "lua:" conservado como atajo legacy
    if (cmd.argv[0] == "lua:") {
        std::vector<std::string> luaArgv = cmd.argv;
        luaArgv[0] = "lua";
        const ShellCommand* luaCmd = findCommand("lua");
        if (luaCmd) {
            return luaCmd->handler(luaArgv, ctx);
        }
    }

    const ShellCommand* builtin = findCommand(cmd.argv[0]);
    if (builtin) {
        return builtin->handler(cmd.argv, ctx);
    }

    if (m_legacyFallback) {
        std::string legacyLine = !cmd.rawText.empty() ? cmd.rawText : reconstructLegacyLine(cmd.argv);
        // Si la linea tenia variables expandidas o comillas, preferir la reconstruccion desde argv
        if (cmd.rawText.find('$') != std::string::npos ||
            cmd.rawText.find('"') != std::string::npos ||
            cmd.rawText.find('\'') != std::string::npos) {
            legacyLine = reconstructLegacyLine(cmd.argv);
        }
        if (m_legacyFallback(legacyLine, ctx.writeOut, ctx.isAborted)) {
            return 0;
        }
    }

    ctx.error("[SHELL] Comando desconocido: \"" + cmd.argv[0] + "\". Escribe 'help' o '?' para ver la lista.\n");
    return 127;
}

int ShellEngine::executeLine(ShellSession& session, const std::string& line, ShellContext& ctx) {
    if (!m_initialized) {
        init();
    }

    ctx.session = &session;

    if (ctx.isAborted && ctx.isAborted()) {
        session.lastExitCode = 130;
        ctx.exitCode = 130;
        return 130;
    }

    if (session.scriptDepth == 0) {
        session.pushHistory(line);
    }

    std::vector<ParsedPipeline> pipelines;
    std::string parseError;
    if (!parseShellLine(line, session, pipelines, parseError)) {
        if (!parseError.empty()) {
            ctx.error(parseError + "\n");
        }
        session.lastExitCode = 2;
        ctx.exitCode = 2;
        return 2;
    }

    if (pipelines.empty()) {
        return session.lastExitCode;
    }

    int lastCode = 0;
    ChainOp prevOp = ChainOp::None;

    for (const auto& pipeline : pipelines) {
        if (ctx.isAborted && ctx.isAborted()) {
            lastCode = 130;
            break;
        }

        if (prevOp == ChainOp::And && lastCode != 0) {
            prevOp = pipeline.nextOp;
            continue;
        }

        std::string pipeData;
        for (size_t stageIdx = 0; stageIdx < pipeline.commands.size(); ++stageIdx) {
            if (ctx.isAborted && ctx.isAborted()) {
                lastCode = 130;
                break;
            }

            const ParsedSimpleCommand& cmd = pipeline.commands[stageIdx];
            const bool isLastStage = (stageIdx + 1 == pipeline.commands.size());
            const bool captureStdout = (!isLastStage) || (cmd.redirect != RedirectMode::None);

            ShellContext stageCtx;
            stageCtx.session = &session;
            stageCtx.isAborted = ctx.isAborted;
            stageCtx.writeErr = ctx.writeErr ? ctx.writeErr : ctx.writeOut;
            stageCtx.stdinData = std::move(pipeData);
            pipeData.clear();

            std::string captured;
            bool truncated = false;

            if (captureStdout) {
                stageCtx.writeOut = [&captured, &truncated](const std::string& chunk) {
                    if (captured.size() >= MAX_PIPE_BUFFER_BYTES) {
                        truncated = true;
                        return;
                    }
                    size_t remain = MAX_PIPE_BUFFER_BYTES - captured.size();
                    if (chunk.size() > remain) {
                        captured.append(chunk.data(), remain);
                        truncated = true;
                    } else {
                        captured += chunk;
                    }
                };
            } else {
                stageCtx.writeOut = ctx.writeOut;
            }

            lastCode = runSimpleCommand(session, cmd, stageCtx);

            if (truncated) {
                ctx.error("[SHELL] Aviso: salida truncada al limite de " +
                          std::to_string(MAX_PIPE_BUFFER_BYTES) + " bytes.\n");
            }

            if (captureStdout && cmd.redirect != RedirectMode::None) {
                std::string target = session.resolvePath(cmd.redirectPath);
                std::string finalData = captured;
                if (cmd.redirect == RedirectMode::Append && cbdos::storage::fileExists(target.c_str())) {
                    finalData = cbdos::storage::readFile(target.c_str()) + captured;
                }
                if (!cbdos::storage::writeFile(target.c_str(), finalData)) {
                    ctx.error("[SHELL] Error escribiendo archivo: " + target + "\n");
                    lastCode = 1;
                }
            } else if (!isLastStage) {
                pipeData = std::move(captured);
            }
        }

        prevOp = pipeline.nextOp;
    }

    session.lastExitCode = lastCode;
    ctx.exitCode = lastCode;
    return lastCode;
}

int ShellEngine::executeScriptFile(ShellSession& session, const std::string& path, ShellContext& ctx) {
    if (!m_initialized) {
        init();
    }

    if (session.scriptDepth >= MAX_SCRIPT_DEPTH) {
        ctx.error("[run] Limite de profundidad de scripts alcanzado (" +
                  std::to_string(MAX_SCRIPT_DEPTH) + ").\n");
        return 1;
    }

    std::string resolved = session.resolvePath(path);
    if (!cbdos::storage::fileExists(resolved.c_str())) {
        ctx.error("[run] Script no encontrado: " + resolved + "\n");
        return 1;
    }

    std::string content = cbdos::storage::readFile(resolved.c_str());
    ScriptDepthGuard guard(session.scriptDepth);

    int lastCode = 0;
    size_t pos = 0;
    while (pos <= content.size()) {
        if (ctx.isAborted && ctx.isAborted()) {
            ctx.error("[run] Script abortado.\n");
            return 130;
        }
        size_t nl = content.find('\n', pos);
        std::string line = (nl == std::string::npos) ? content.substr(pos) : content.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (!line.empty()) {
            lastCode = executeLine(session, line, ctx);
        }
        if (nl == std::string::npos) break;
        pos = nl + 1;
    }

    session.lastExitCode = lastCode;
    ctx.exitCode = lastCode;
    return lastCode;
}

} // namespace shell
} // namespace cbdos
