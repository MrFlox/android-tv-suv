-- Mistvale. Save this file while watch.ps1 is running.
local walk, run = 3.8, 6.6           -- metres per second
local turn, look = 1.95, 1.45        -- radians per second
local day_seconds = 120
local fog_distance = 53
local vsync = false                   -- request uncapped rendering
local weather = "auto"               -- auto, clear, rain, storm
-- 1 = left X, 2 = left Y, 3 = right X, 4 = right Y. Negate to invert.
local strafe, forward, yaw, pitch = 1, 2, 3, 4
local jump_speed, gravity = 5.6, 16
-- Pro Controller on Mi Box: A (right), B (bottom), X (top).
local interact_key, sprint_key, jump_key = 305, 304, 307

-- Called once per active frame. State belongs to the engine.
return function(warming, indoors, rain, heat, wood, seconds)
    local heat_rate = warming and 8 or -0.65
    -- Example: if rain > 0.5 and not indoors and not warming then heat_rate = -1.5 end
    return walk, run, turn, look, day_seconds, fog_distance, weather, heat_rate,
           strafe, forward, yaw, pitch, jump_speed, gravity,
           interact_key, sprint_key, jump_key, vsync
end
