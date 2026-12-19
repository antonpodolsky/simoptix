-- Copyright (C) 2026 Anton Podolsky
-- SPDX-License-Identifier: GPL-2.0-or-later
-- The steps of the coach test's check of the voice sample (voice_picks.cpp), in OBS. OBS loads this script
-- with the test's scene. Each step makes the calls that OBS makes when the user changes a setting in the
-- properties window, or presses Cancel or Undo. It first writes "STEP <name>" to OBS's log.

local obs = obslua

local TICK_MS = 250

local ticks = 0
local before_pick = nil  -- the Voice setting before the last pick
local next_tick = nil    -- what the next tick does first

local function find_coach()
    for _, source in ipairs(obs.obs_enum_sources() or {}) do
        if obs.obs_source_get_unversioned_id(source) == "simoptix_coach_overlay" then
            return source
        end
    end

    return nil
end

-- Sets one setting as the window does: in the source's settings, then the source's update, then the
-- property's callback. The window made its properties before that. OBS runs the update on its graphics
-- thread, before or after the callback. With `late`, the callback comes one tick later, so after the update.
local function change(source, key, set, late)
    local settings = obs.obs_source_get_settings(source)
    local properties = obs.obs_source_properties(source)
    set(settings)
    obs.obs_source_update(source, settings)

    local function call_back()
        obs.obs_property_modified(obs.obs_properties_get(properties, key), settings)
        obs.obs_properties_destroy(properties)
        obs.obs_data_release(settings)
    end

    if late then
        next_tick = call_back
    else
        call_back()
    end
end

local function pick(voice, late)
    return function(source)
        local settings = obs.obs_source_get_settings(source)
        before_pick = obs.obs_data_get_string(settings, "voice")
        obs.obs_data_release(settings)

        change(source, "voice", function(data)
            obs.obs_data_set_string(data, "voice", voice)
        end, late)
    end
end

local function set_debug(on)
    return function(source)
        change(source, "debug", function(data)
            obs.obs_data_set_bool(data, "debug", on)
        end)
    end
end

-- The window makes the properties again when it opens, which runs each property's callback.
local function open_properties(source)
    obs.obs_properties_destroy(obs.obs_source_properties(source))
end

local function set_theme(source)
    change(source, "theme", function(data)
        obs.obs_data_set_string(data, "theme", "oled")
    end)
end

-- Cancel only updates the source, with the settings from before.
local function cancel(source)
    local settings = obs.obs_data_create()
    obs.obs_data_set_string(settings, "voice", before_pick)
    obs.obs_source_update(source, settings)
    obs.obs_data_release(settings)
end

-- Undo also updates the source with the settings from before. An open properties window then makes its
-- properties again.
local function undo(source)
    cancel(source)
    open_properties(source)
end

-- Each step's time, in seconds after the script's start. A sample is about 5 s long, and starts about 2 s
-- after its pick.
local steps = {
    {at = 5, name = "open", run = open_properties},
    {at = 6, name = "theme", run = set_theme},
    {at = 7, name = "debug off", run = set_debug(false)},
    {at = 8, name = "debug on", run = set_debug(true)},
    {at = 16, name = "pick", run = pick("bm_george")},
    {at = 27, name = "pick two: the first", run = pick("bf_emma")},
    {at = 27.5, name = "pick two: the second", run = pick("bm_fable")},
    {at = 38, name = "pick before cancel", run = pick("af_bella")},
    {at = 41.5, name = "cancel", run = cancel},
    {at = 49, name = "pick before off", run = pick("am_michael")},
    {at = 52.5, name = "off", run = pick("off")},
    {at = 55, name = "late pick", run = pick("af_heart", true)},
    {at = 66, name = "pick before undo", run = pick("bm_george")},
    {at = 69.5, name = "undo", run = undo},
    {at = 77, name = "end", run = function() end},
}

local function tick()
    ticks = ticks + 1

    if next_tick ~= nil then
        next_tick()
        next_tick = nil
    end

    for _, step in ipairs(steps) do
        if step.at * 1000 == ticks * TICK_MS then
            print("STEP " .. step.name)
            local source = find_coach()

            if source ~= nil then
                step.run(source)
            end
        end
    end
end

function script_load()
    obs.timer_add(tick, TICK_MS)
end
