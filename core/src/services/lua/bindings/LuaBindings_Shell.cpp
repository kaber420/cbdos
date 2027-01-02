#include "cbdos/shell.hpp"
#include "LuaBridge_Internal.hpp"

#include <string>

static int lua_shell_exec(lua_State* L) {
    const char* line = luaL_checkstring(L, 1);
    auto& engine = cbdos::shell::ShellEngine::getInstance();
    engine.init();

    std::string output;
    cbdos::shell::ShellContext ctx;
    ctx.writeOut = [&output](const std::string& chunk) {
        if (output.size() >= cbdos::shell::MAX_PIPE_BUFFER_BYTES) return;
        size_t remain = cbdos::shell::MAX_PIPE_BUFFER_BYTES - output.size();
        output.append(chunk.data(), chunk.size() > remain ? remain : chunk.size());
    };
    ctx.writeErr = ctx.writeOut;

    int exitCode = engine.executeLine(engine.getDefaultSession(), line ? line : "", ctx);
    lua_pushlstring(L, output.data(), output.size());
    lua_pushinteger(L, exitCode);
    return 2;
}

static int lua_shell_cwd(lua_State* L) {
    auto& engine = cbdos::shell::ShellEngine::getInstance();
    engine.init();
    const std::string& cwd = engine.getDefaultSession().cwd;
    lua_pushlstring(L, cwd.data(), cwd.size());
    return 1;
}

void registerShellAPI(lua_State* L) {
    lua_newtable(L);

    lua_pushcfunction(L, lua_shell_exec);
    lua_setfield(L, -2, "exec");
    lua_pushcfunction(L, lua_shell_cwd);
    lua_setfield(L, -2, "cwd");

    lua_setfield(L, -2, "shell");
}
