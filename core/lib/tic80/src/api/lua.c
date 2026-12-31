// MIT License

// Copyright (c) 2017 Vadim Grigoruk @nesbox // grigoruk@gmail.com

// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:

// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.

// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include "core/core.h"
#include "luaapi.h"
#include "tic80_cbdos_port.h"

#include <stdlib.h>
#include <string.h>
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
#include <ctype.h>

typedef struct {
    size_t used;
    size_t limit;
} TicLuaMemStats;

static TicLuaMemStats s_luaMemStats = {0, TIC80_LUA_MAX_MEM_BYTES};

static void* tic80_lua_alloc(void* ud, void* ptr, size_t osize, size_t nsize)
{
    TicLuaMemStats* stats = (TicLuaMemStats*)ud;
    if(nsize == 0)
    {
        if(ptr)
        {
            if(stats->used >= osize) stats->used -= osize;
            else stats->used = 0;
            tic80_cbdos_free(ptr);
        }
        return NULL;
    }

    size_t prev = ptr ? osize : 0;
    if(nsize > prev)
    {
        size_t delta = nsize - prev;
        if(stats->used + delta > stats->limit)
            return NULL;
    }

    void* np = ptr ? tic80_cbdos_realloc(ptr, nsize) : tic80_cbdos_alloc(nsize);
    if(np)
    {
        if(nsize >= prev) stats->used += (nsize - prev);
        else if(stats->used >= (prev - nsize)) stats->used -= (prev - nsize);
        else stats->used = 0;
    }
    return np;
}

static void tic80_lua_instr_hook(lua_State* L, lua_Debug* ar)
{
    (void)ar;
    luaL_error(L, "TIC-80 instruction limit exceeded");
}

void tic80_lua_reset_hook(void* corePtr)
{
    tic_core* core = (tic_core*)corePtr;
    if(core && core->currentVM)
    {
        lua_sethook((lua_State*)core->currentVM, tic80_lua_instr_hook,
                    LUA_MASKCOUNT, TIC80_LUA_MAX_INSTR_PER_FRAME);
    }
}

static bool initLua(tic_mem* tic, const char* code)
{
    tic_core* core = (tic_core*)tic;

    luaapi_close(tic);
    s_luaMemStats.used = 0;
    s_luaMemStats.limit = TIC80_LUA_MAX_MEM_BYTES;

    lua_State* lua = core->currentVM = lua_newstate(tic80_lua_alloc, &s_luaMemStats);
    if(!lua)
    {
        core->data->error(core->data->data, "TIC-80 Lua VM out of memory");
        return false;
    }
    luaapi_open(lua);

    luaapi_init(core);
    tic80_lua_reset_hook(core);

    {
        lua_State* vm = core->currentVM;

        lua_settop(vm, 0);

        if(luaL_loadstring(vm, code) != LUA_OK || lua_pcall(vm, 0, LUA_MULTRET, 0) != LUA_OK)
        {
            core->data->error(core->data->data, lua_tostring(vm, -1));
            return false;
        }
    }

    return true;
}

static const char* const LuaKeywords[] =
    {
        "and", "break", "do", "else", "elseif",
        "end", "false", "for", "function", "goto", "if",
        "in", "local", "nil", "not", "or", "repeat",
        "return", "then", "true", "until", "while",
        "self"};

static inline bool isalnum_(char c)
{
    return isalnum((u8)c) || c == '_';
}

static const tic_outline_item* getLuaOutline(const char* code, s32* size)
{
    enum
    {
        Size = sizeof(tic_outline_item)
    };

    *size = 0;

    static tic_outline_item* items = NULL;

    if(items)
    {
        free(items);
        items = NULL;
    }

    const char* ptr = code;

    while(true)
    {
        static const char FuncString[] = "function ";

        ptr = strstr(ptr, FuncString);

        if(ptr)
        {
            ptr += sizeof FuncString - 1;

            const char* start = ptr;
            const char* end = start;

            while(*ptr)
            {
                char c = *ptr;

                if(isalnum_(c) || c == ':' || c == '.')
                    ;
                else if(c == '(')
                {
                    end = ptr;
                    break;
                }
                else
                    break;

                ptr++;
            }

            if(end > start)
            {
                items = realloc(items, (*size + 1) * Size);

                items[*size].pos = start;
                items[*size].size = (s32)(end - start);

                (*size)++;
            }
        }
        else
            break;
    }

    return items;
}

static void evalLua(tic_mem* tic, const char* code)
{
    tic_core* core = (tic_core*)tic;
    lua_State* lua = core->currentVM;

    if(!lua) return;

    lua_settop(lua, 0);

    if(luaL_loadstring(lua, code) != LUA_OK || lua_pcall(lua, 0, LUA_MULTRET, 0) != LUA_OK)
    {
        core->data->error(core->data->data, lua_tostring(lua, -1));
    }
}

// Whether a Lua message line carries a source position: chunk:line: <text>.
static bool luaHasPosition(const char* line, const char* end)
{
    for(const char* ptr = line; ptr < end; ptr++)
        if(*ptr == ':' && ptr + 1 < end && isdigit((u8)ptr[1]))
        {
            const char* num = ptr + 1;

            while(num < end && isdigit((u8)*num))
                num++;

            if(num + 1 < end && num[0] == ':' && num[1] == ' ')
                return true;
        }

    return false;
}

// The line's position when its chunk id is the cart's own. A cut chunk id has
// "..."; one Lua did not cut can only be a one-line source, the whole code.
static bool luaCartPosition(const char* line, const char* end, const char* code, s32 codeSize, bool codeSingle, s32* value)
{
    static const char Prefix[] = "[string \"";
    const char* chunk = strstr(line, Prefix);

    if(!chunk || chunk >= end)
        return false;

    const char* body = chunk + sizeof Prefix - 1;
    const char* close = strstr(body, "\"]:");

    if(!close || close >= end)
        return false;

    const bool truncated = close - body >= 3 && memcmp(close - 3, "...", 3) == 0;
    const s32 size = (s32)(close - body) - (truncated ? 3 : 0);

    if(size <= 0 || size > codeSize || memcmp(body, code, size) != 0)
        return false;

    if(!truncated && (!codeSingle || size != codeSize))
        return false;

    const char* num = close + 3;
    s32 lineValue = 0;

    while(num < end && isdigit((u8)*num))
        lineValue = lineValue * 10 + (*num++ - '0');

    if(num == close + 3 || num >= end || *num != ':')
        return false;

    *value = lineValue;
    return true;
}

// A Lua message names its source by the chunk id: [string "<first line>"...].
// Only the cart's own chunk starts with the cart's first line, so an eval
// snippet or a file cannot point into the cart's code.
static s32 luaErrorLine(tic_mem* memory, const char* text)
{
    const char* code = memory->cart.code.data;
    const char* codeEnd = strchr(code, '\n');
    const s32 codeSize = codeEnd ? (s32)(codeEnd - code) : (s32)strlen(code);
    const bool codeSingle = codeEnd == NULL;

    const char* firstEnd = strchr(text, '\n');
    if(!firstEnd)
        firstEnd = text + strlen(text);

    s32 value = 0;

    // A position in the message is the error's own: when it names another
    // chunk, the error is not in the cart and the traceback is not consulted.
    if(luaHasPosition(text, firstEnd))
        return luaCartPosition(text, firstEnd, code, codeSize, codeSingle, &value) ? value : 0;

    // No position in the message: the first traceback frame of the cart.
    for(const char* line = *firstEnd ? firstEnd + 1 : firstEnd; *line;)
    {
        const char* end = strchr(line, '\n');
        if(!end)
            end = line + strlen(line);

        if(luaCartPosition(line, end, code, codeSize, codeSingle, &value))
            return value;

        line = *end ? end + 1 : end;
    }

    return 0;
}

// Demo carts removed in TIC-80 Lite (zero embedded ROMs, minimal Flash footprint).
TIC_EXPORT const tic_script EXPORT_SCRIPT(Lua) =
    {
        .id = 10,
        .name = "lua",
        .fileExtension = ".lua",
        .projectComment = "--",
        {
            .init = initLua,
            .close = luaapi_close,
            .tick = luaapi_tick,
            .boot = luaapi_boot,

            .callback =
                {
                    .scanline = luaapi_scn,
                    .border = luaapi_bdr,
                    .menu = luaapi_menu,
                },
        },

        .getOutline = getLuaOutline,
        .eval = evalLua,
        .errorLine = luaErrorLine,

        .blockCommentStart = "--[[",
        .blockCommentEnd = "]]",
        .blockCommentStart2 = NULL,
        .blockCommentEnd2 = NULL,
        .singleComment = "--",
        .blockStringStart = "[[",
        .blockStringEnd = "]]",
        .stdStringStartEnd = "\'\"",
        .blockEnd = "end",

        .keywords = LuaKeywords,
        .keywordsCount = COUNT_OF(LuaKeywords),

        .demo = {NULL, 0, NULL},
        .mark = {NULL, 0, NULL},

        .demos = NULL,
};

#if !defined(TIC_RUNTIME_STATIC)

#include "../../build/runtime_versions.h"
TIC_EXPORT const char* SCRIPT_RUNTIME_VERSION = TIC_RUNTIME_VERSION_LUA;

#endif