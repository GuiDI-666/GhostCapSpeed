#pragma once

#include "framework.h"

namespace LuaExecutor
{
    // Accepts UTF-8 Lua source and converts it to GBK before dispatching.
    bool Execute(const std::string& scriptUtf8);
}
