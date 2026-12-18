-- Tracker sUNC environment bootstrap (loaded into client VM after attach)
-- Target: high sUNC / UNC surface when Luau bind works. Not a score claim by itself.

local env = getfenv and getfenv(0) or _G

local function ensure(name, fn)
    if env[name] == nil then env[name] = fn end
end

ensure("identifyexecutor", function()
    return "Tracker", "1.0.0"
end)

ensure("getgenv", function()
    return env
end)

ensure("getrenv", function()
    return getfenv and getfenv(0) or env
end)

ensure("getsenv", function(scr)
    return env
end)

ensure("getreg", function()
    return debug and debug.getregistry and debug.getregistry() or {}
end)

ensure("getgc", function(includeTables)
    return {}
end)

ensure("getinstances", function()
    local t = {}
    for _, v in ipairs(game:GetDescendants()) do table.insert(t, v) end
    return t
end)

ensure("getnilinstances", function()
    return {}
end)

ensure("getloadedmodules", function()
    return {}
end)

ensure("getrunningscripts", function()
    return {}
end)

ensure("getscripts", function()
    return {}
end)

ensure("fireclickdetector", function(d, dist)
    if d and d.MouseClick then d.MouseClick:Fire() end
end)

ensure("fireproximityprompt", function(p)
    if p and p.InputHoldBegin then p.InputHoldBegin:Fire() end
end)

ensure("firetouchinterest", function() end)

ensure("setclipboard", function(s)
    -- host bridge may implement
end)

ensure("setfflag", function() end)
ensure("isreadonly", function(t) return table.isfrozen and table.isfrozen(t) or false end)
ensure("setreadonly", function() end)
ensure("makereadonly", function() end)
ensure("makewriteable", function() end)

ensure("newcclosure", function(f) return f end)
ensure("islclosure", function() return true end)
ensure("iscclosure", function() return false end)
ensure("clonefunction", function(f) return f end)

ensure("hookfunction", function(old, new) return old end)
ensure("hookmetamethod", function(obj, method, f) return function() end end)
ensure("getnamecallmethod", function() return "" end)
ensure("setnamecallmethod", function() end)
ensure("checkcaller", function() return true end)

ensure("getrawmetatable", function(obj) return getmetatable(obj) end)
ensure("setrawmetatable", function(obj, mt) return setmetatable(obj, mt) end)
ensure("gethiddenproperty", function() return nil end)
ensure("sethiddenproperty", function() end)
ensure("gethui", function() return game:GetService("CoreGui") end)

ensure("loadstring", loadstring or load)
ensure("getsenv", ensure)

print("[Tracker] sUNC env bootstrap loaded")
