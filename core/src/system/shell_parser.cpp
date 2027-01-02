#include "cbdos/shell.hpp"

#include <cctype>
#include <string>
#include <vector>

namespace cbdos {
namespace shell {

void ShellSession::pushHistory(const std::string& line) {
    size_t start = 0;
    while (start < line.size() && (line[start] == ' ' || line[start] == '\t' || line[start] == '\r' || line[start] == '\n')) {
        ++start;
    }
    size_t end = line.size();
    while (end > start && (line[end - 1] == ' ' || line[end - 1] == '\t' || line[end - 1] == '\r' || line[end - 1] == '\n')) {
        --end;
    }
    if (start >= end) return;

    std::string trimmed = line.substr(start, end - start);
    if (!history.empty() && history.back() == trimmed) return;

    if (history.size() >= MAX_HISTORY) {
        history.erase(history.begin());
    }
    history.push_back(trimmed);
}

std::string ShellSession::getEnv(const std::string& key, const std::string& defaultVal) const {
    auto it = env.find(key);
    if (it != env.end()) {
        return it->second;
    }
    return defaultVal;
}

void ShellSession::setEnv(const std::string& key, const std::string& value) {
    if (key.empty()) return;
    env[key] = value;
}

void ShellSession::unsetEnv(const std::string& key) {
    env.erase(key);
}

std::string ShellSession::resolvePath(const std::string& inputPath) const {
    std::string combined;
    if (inputPath.empty()) {
        combined = cwd.empty() ? "/" : cwd;
    } else if (inputPath[0] == '/') {
        combined = inputPath;
    } else {
        std::string base = cwd.empty() ? "/" : cwd;
        if (base.back() != '/') {
            base.push_back('/');
        }
        combined = base + inputPath;
    }

    std::vector<std::string> parts;
    size_t i = 0;
    while (i < combined.size()) {
        while (i < combined.size() && combined[i] == '/') {
            ++i;
        }
        if (i >= combined.size()) break;
        size_t start = i;
        while (i < combined.size() && combined[i] != '/') {
            ++i;
        }
        std::string seg = combined.substr(start, i - start);
        if (seg == ".") {
            continue;
        }
        if (seg == "..") {
            if (!parts.empty()) {
                parts.pop_back();
            }
            continue;
        }
        parts.push_back(seg);
    }

    if (parts.empty()) {
        return "/";
    }

    std::string normalized;
    for (const auto& p : parts) {
        normalized.push_back('/');
        normalized += p;
    }
    return normalized;
}

namespace {

static std::string trimText(const std::string& s) {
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

static bool isVarChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

static std::string expandVariable(const std::string& line, size_t& pos, const ShellSession& session) {
    // Assumes line[pos] == '$'
    if (pos + 1 >= line.size()) {
        ++pos;
        return "$";
    }

    char next = line[pos + 1];
    if (next == '?') {
        pos += 2;
        return std::to_string(session.lastExitCode);
    }

    if (next == '{') {
        size_t close = line.find('}', pos + 2);
        if (close == std::string::npos) {
            ++pos;
            return "$";
        }
        std::string key = line.substr(pos + 2, close - (pos + 2));
        pos = close + 1;
        if (key == "?") {
            return std::to_string(session.lastExitCode);
        }
        return session.getEnv(key, "");
    }

    if (isVarChar(next)) {
        size_t start = pos + 1;
        size_t end = start;
        while (end < line.size() && isVarChar(line[end])) {
            ++end;
        }
        std::string key = line.substr(start, end - start);
        pos = end;
        return session.getEnv(key, "");
    }

    ++pos;
    return "$";
}

enum class TokKind {
    Word,
    Pipe,
    Semi,
    And,
    RedirOut,
    RedirAppend
};

struct Token {
    TokKind kind = TokKind::Word;
    std::string text;
    size_t start = 0;
    size_t end = 0;
};

static bool tokenizeLine(const std::string& line,
                         const ShellSession& session,
                         std::vector<Token>& outTokens,
                         std::string& outError) {
    size_t i = 0;
    const size_t n = line.size();

    while (i < n) {
        while (i < n && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r')) {
            ++i;
        }
        if (i >= n) break;

        if (line[i] == '\n') {
            Token tok;
            tok.kind = TokKind::Semi;
            tok.text = ";";
            tok.start = i;
            tok.end = i + 1;
            outTokens.push_back(tok);
            ++i;
            continue;
        }

        // Comentario '#' al inicio de token
        if (line[i] == '#') {
            while (i < n && line[i] != '\n') {
                ++i;
            }
            continue;
        }

        // Operadores fuera de comillas
        if (line[i] == ';') {
            outTokens.push_back({TokKind::Semi, ";", i, i + 1});
            ++i;
            continue;
        }
        if (line[i] == '|') {
            if (i + 1 < n && line[i + 1] == '|') {
                outError = "[SHELL] Error de sintaxis: operador '||' no soportado aun.";
                return false;
            }
            outTokens.push_back({TokKind::Pipe, "|", i, i + 1});
            ++i;
            continue;
        }
        if (line[i] == '&') {
            if (i + 1 < n && line[i + 1] == '&') {
                outTokens.push_back({TokKind::And, "&&", i, i + 2});
                i += 2;
                continue;
            }
            outError = "[SHELL] Error de sintaxis: usa '&&' para encadenamiento condicional.";
            return false;
        }
        if (line[i] == '>') {
            if (i + 1 < n && line[i + 1] == '>') {
                outTokens.push_back({TokKind::RedirAppend, ">>", i, i + 2});
                i += 2;
                continue;
            }
            outTokens.push_back({TokKind::RedirOut, ">", i, i + 1});
            ++i;
            continue;
        }

        // Token tipo palabra (con comillas, escapes y expansion de variables)
        size_t tokStart = i;
        std::string word;
        bool inSingle = false;
        bool inDouble = false;

        while (i < n) {
            char c = line[i];

            if (inSingle) {
                if (c == '\'') {
                    inSingle = false;
                    ++i;
                } else {
                    word.push_back(c);
                    ++i;
                }
                continue;
            }

            if (inDouble) {
                if (c == '"') {
                    inDouble = false;
                    ++i;
                } else if (c == '\\' && i + 1 < n) {
                    char esc = line[i + 1];
                    if (esc == '"' || esc == '\\' || esc == '$' || esc == '`') {
                        word.push_back(esc);
                        i += 2;
                    } else if (esc == 'n') {
                        word.push_back('\n');
                        i += 2;
                    } else if (esc == 't') {
                        word.push_back('\t');
                        i += 2;
                    } else {
                        word.push_back(c);
                        ++i;
                    }
                } else if (c == '$') {
                    word += expandVariable(line, i, session);
                } else {
                    word.push_back(c);
                    ++i;
                }
                continue;
            }

            // Fuera de comillas
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n' ||
                c == ';' || c == '|' || c == '&' || c == '>') {
                break;
            }
            if (c == '\'') {
                inSingle = true;
                ++i;
            } else if (c == '"') {
                inDouble = true;
                ++i;
            } else if (c == '\\' && i + 1 < n) {
                word.push_back(line[i + 1]);
                i += 2;
            } else if (c == '$') {
                word += expandVariable(line, i, session);
            } else {
                word.push_back(c);
                ++i;
            }
        }

        if (inSingle) {
            outError = "[SHELL] Error de sintaxis: comilla simple (') sin cerrar.";
            return false;
        }
        if (inDouble) {
            outError = "[SHELL] Error de sintaxis: comilla doble (\") sin cerrar.";
            return false;
        }

        outTokens.push_back({TokKind::Word, std::move(word), tokStart, i});
    }

    return true;
}

} // namespace

bool parseShellLine(const std::string& line,
                    const ShellSession& session,
                    std::vector<ParsedPipeline>& outPipelines,
                    std::string& outError) {
    outPipelines.clear();
    outError.clear();

    if (line.size() > MAX_LINE_LENGTH) {
        outError = "[SHELL] Error: linea excede el limite maximo de " +
                   std::to_string(MAX_LINE_LENGTH) + " bytes.";
        return false;
    }

    std::vector<Token> tokens;
    if (!tokenizeLine(line, session, tokens, outError)) {
        return false;
    }
    if (tokens.empty()) {
        return true;
    }

    ParsedPipeline currentPipeline;
    ParsedSimpleCommand currentCmd;
    size_t rawStart = 0;
    size_t rawEnd = 0;
    bool hasRaw = false;

    auto flushCmd = [&]() -> bool {
        if (currentCmd.argv.empty()) {
            if (currentCmd.redirect != RedirectMode::None) {
                outError = "[SHELL] Error de sintaxis: redireccion sin comando.";
                return false;
            }
            return true;
        }
        if (hasRaw && rawEnd >= rawStart && rawEnd <= line.size()) {
            currentCmd.rawText = trimText(line.substr(rawStart, rawEnd - rawStart));
        }
        currentPipeline.commands.push_back(std::move(currentCmd));
        currentCmd = ParsedSimpleCommand{};
        hasRaw = false;
        return true;
    };

    auto flushPipeline = [&](ChainOp op) -> bool {
        if (!flushCmd()) return false;
        if (!currentPipeline.commands.empty()) {
            currentPipeline.nextOp = op;
            outPipelines.push_back(std::move(currentPipeline));
            currentPipeline = ParsedPipeline{};
        } else if (op == ChainOp::And) {
            outError = "[SHELL] Error de sintaxis: operador '&&' inesperado.";
            return false;
        }
        return true;
    };

    for (size_t i = 0; i < tokens.size(); ++i) {
        const Token& tok = tokens[i];

        if (tok.kind == TokKind::Word) {
            if (!hasRaw) {
                rawStart = tok.start;
                hasRaw = true;
            }
            rawEnd = tok.end;
            currentCmd.argv.push_back(tok.text);
        } else if (tok.kind == TokKind::RedirOut || tok.kind == TokKind::RedirAppend) {
            if (i + 1 >= tokens.size() || tokens[i + 1].kind != TokKind::Word) {
                outError = "[SHELL] Error de sintaxis: falta archivo destino despues de '" + tok.text + "'.";
                return false;
            }
            currentCmd.redirect = (tok.kind == TokKind::RedirAppend) ? RedirectMode::Append : RedirectMode::Truncate;
            currentCmd.redirectPath = tokens[++i].text;
        } else if (tok.kind == TokKind::Pipe) {
            if (currentCmd.argv.empty()) {
                outError = "[SHELL] Error de sintaxis: operador '|' inesperado.";
                return false;
            }
            if (!flushCmd()) return false;
        } else if (tok.kind == TokKind::Semi) {
            if (!flushPipeline(ChainOp::Semicolon)) return false;
        } else if (tok.kind == TokKind::And) {
            if (currentCmd.argv.empty() && currentPipeline.commands.empty()) {
                outError = "[SHELL] Error de sintaxis: operador '&&' inesperado.";
                return false;
            }
            if (!flushPipeline(ChainOp::And)) return false;
        }
    }

    if (!flushPipeline(ChainOp::None)) return false;
    return true;
}

} // namespace shell
} // namespace cbdos
