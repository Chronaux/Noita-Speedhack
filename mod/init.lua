local gui
local native
local error_text
local visible = true
local speed = 1
local last_speed = 2
local presets = {1, 2, 3, 5, 10, 20, 50, 100}
local keys = {}
local measured = 0
local sample_time, sample_frame
local function init()
    if native or error_text then return end
    local ok, result = pcall(function()
        local ffi = require("ffi")
        ffi.cdef[[
            int nsh_init(void);
            void nsh_set_speed(double speed);
            double nsh_real_seconds(void);
            int nsh_key_down(int key);
        ]]
        local dll = ffi.load("mods/noita-speedhack/noita_speedhack.dll")
        local status = dll.nsh_init()
        if status <= 0 then error("Native initialization failed: " .. status) end
        return dll
    end)
    if ok then native = result else
        error_text = tostring(result)
        print("[Noita Speedhack] " .. error_text)
    end
end
local function set_speed(value)
    if not native then return end
    value = math.max(1, math.min(100, math.floor(value + 0.5)))
    if value > 1 then last_speed = value end
    if value ~= speed then
        native.nsh_set_speed(value)
        speed = value
        sample_time, sample_frame = nil, nil
    end
end
local function pressed(key)
    local down = native.nsh_key_down(key) ~= 0
    local old = keys[key]
    keys[key] = down
    return down and not old
end
local function step(direction)
    if direction > 0 then
        for _, v in ipairs(presets) do
            if v > speed then set_speed(v); return end
        end
    else
        for i = #presets, 1, -1 do
            if presets[i] < speed then set_speed(presets[i]); return end
        end
    end
end
function OnWorldInitialized()
    init()
    if native then native.nsh_set_speed(1) end
    speed, last_speed = 1, 2
    measured, sample_time, sample_frame = 0, nil, nil
    keys = {}
end
function OnWorldPostUpdate()
    init()
    if not gui then gui = GuiCreate() end
    GuiStartFrame(gui)
    if not native then
        GuiText(gui, 8, 48, "Speedhack unavailable; see game log.")
        return
    end
    if pressed(0x75) then visible = not visible end -- F6
    if pressed(0x76) then step(-1) end -- F7
    if pressed(0x77) then step(1) end -- F8
    if pressed(0x78) then set_speed(1) end -- F9
    if pressed(0x79) then -- F10
        if speed == 1 then set_speed(last_speed) else set_speed(1) end
    end
    local now, frame = native.nsh_real_seconds(), GameGetFrameNum()
    if not sample_time or frame < sample_frame then
        sample_time, sample_frame = now, frame
    elseif now - sample_time >= 0.5 then
        measured = (frame - sample_frame) / ((now - sample_time) * 60)
        sample_time, sample_frame = now, frame
    end
    if not visible then
        GuiText(gui, 8, 48, string.format("Speed: %dx (F6)", speed))
        return
    end
    local x, y = 8, 48
    GuiText(gui, x, y, string.format("Speedhack | Target %dx", speed))
    GuiText(gui, x, y + 10, string.format("Actual ~%.2fx (updates/sec)", measured))
    local value = GuiSlider(gui, 1101, x, y + 22, "Speed", speed, 1, 100, 1, 1, "%.0f", 100)
    if value then set_speed(value) end
    local px = x
    for i, v in ipairs(presets) do
        if GuiButton(gui, 1200 + i, px, y + 36, tostring(v) .. "x") then set_speed(v) end
        px = px + (v >= 100 and 26 or v >= 10 and 23 or 18)
    end
    if GuiButton(gui, 1301, x, y + 48, "Reset (F9)") then set_speed(1) end
    if GuiButton(gui, 1302, x + 65, y + 48, "Hide (F6)") then visible = false end
    GuiText(gui, x, y + 60, "F7/F8: preset | F10: toggle")
end
