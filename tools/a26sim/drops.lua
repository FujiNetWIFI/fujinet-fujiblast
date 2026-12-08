-- drops.lua -- what becomes of a fire press in play: was a drop queued (and
-- if not, why), how long until a bomb is drawn on its tile, did the server
-- take it. Also how often my position (an M frame) goes out.
--
--   DRIVE_LUA=.../live.lua A26_WANDER=1 LUA=drops tools/a26rig/wan.sh OUT SECS
--
-- A bomb is DRAWN when the tile's middle bar (entry 3, the fixed band) has
-- all three pixels lit in the playfield tables: only a bomb's art does
-- (tools/a26/mkarena.py ART6). TAKEN: its map byte became T_BOMB or T_DUD.
if os.getenv("DRIVE_LUA") then dofile(os.getenv("DRIVE_LUA")) end
local sp = manager.machine.devices[":maincpu"].spaces["program"]
local zp = dofile(os.getenv("A26_ZP") or "build/a26/zp.lua")
local COLS, T_BOMB, T_DUD, T_PEND, SC_ARENA = 13, 4, 5, 18, 0x10
local GIVEUP = 240                      -- frames a drop may take to be taken

local function mapaddr(t)
    local r, c = t // COLS, t % COLS
    return 0x1800 + (r >> 1) * 128 + 83 + 13 * (r & 1) + c
end

-- column -> the playfield (plane, bit) pairs of its three pixels (reg_lists)
local colbits = {}
for reg = 0, 5 do
    local half, kind = reg // 3, reg % 3
    local base = 20 * half + ({ 0, 4, 12 })[kind + 1]
    local ln = ({ 4, 8, 8 })[kind + 1]
    for c = 0, COLS - 1 do
        for k = 0, 2 do
            local px = 3 * c + k
            if px >= base and px < base + ln then
                local i = px - base
                local m = (kind == 0) and (1 << (4 + i)) or ((kind == 1) and (1 << (7 - i)) or (1 << i))
                colbits[c] = colbits[c] or {}
                table.insert(colbits[c], { reg, m })
            end
        end
    end
end

local function drawn(t)
    local r, c = t // COLS, t % COLS
    for _, pb in ipairs(colbits[c]) do
        if sp:read_u8(zp.PFT0 + pb[1] * 128 + 6 * r + 3) & pb[2] == 0 then return false end
    end
    return true
end

local frame = 0
local open, done = {}, {}
local press = { n = 0, queued = 0, busy = 0, tile = 0, out = 0, throw = 0, other = 0 }
local tilecodes = {}
local lastfire, waitq = false, nil
local mstate, mlast, mgaps = 0, nil, {}

local function inplay()
    local m = sp:read_u8(zp.MYSEAT)
    return sp:read_u8(zp.PHASE) == 2 and m < 4 and (sp:read_u8(zp.ALIVE) >> m) & 1 == 1
        and sp:read_u8(zp.MSCR) == SC_ARENA, m
end

-- INPUT (the overscan, once a frame) reads INPT4; FIRE acts on it in the
-- next vblank. So a press, and the state it meets, are taken here.
_G._dr0 = sp:install_read_tap(0x0C, 0x0C, "dr_inpt4", function(off, data)
    local fire = (data & 0x80) == 0
    local ok, m = inplay()
    if fire and not lastfire and ok and not waitq then
        local x, y = sp:read_u8(zp.BX + m), sp:read_u8(zp.BY + m)
        local c, r = math.min((x + 8) >> 4, COLS - 1), math.min((y + 8) >> 4, 10)
        local code = sp:read_u8(mapaddr(r * COLS + c))
        local why = "other"
        if sp:read_u8(zp.LACT) ~= 0 then why = "busy"
        elseif (sp:read_u8(zp.MFLG) & 2) ~= 0 and (code == T_BOMB or code == T_PEND) then why = "throw"
        elseif code ~= 0 then why = "tile"
        elseif sp:read_u8(zp.MOUT) >= sp:read_u8(zp.MBOMB) then why = "out" end
        press.n = press.n + 1
        waitq = { at = frame, why = why, code = code }
    end
    lastfire = fire
end)

-- FIRE writes LA1, LA2, then LACT: a drop queued; POSTWRITE clears LACT: sent
_G._dr1 = sp:install_write_tap(zp.LACT, zp.LACT, "dr_lact", function(off, data)
    if data == 1 then
        open[#open + 1] = { tile = sp:read_u8(zp.LA1), tq = frame }
        if waitq then waitq.got = true end
    elseif data == 0 then
        for _, d in ipairs(open) do if not d.ts then d.ts = frame end end
    end
end)

-- an M frame: 'M' into RAW, then my x and y
_G._dr2 = sp:install_write_tap(zp.RAW, zp.RAW + 2, "dr_raw", function(off, data)
    local m = sp:read_u8(zp.MYSEAT)
    if m > 3 then mstate = 0 return end
    if off == zp.RAW then
        mstate = (data == 77) and 1 or 0
    elseif off == zp.RAW + 1 then
        mstate = (mstate == 1 and data == sp:read_u8(zp.BX + m)) and 2 or 0
    elseif mstate == 2 then
        if data == sp:read_u8(zp.BY + m) and inplay() then
            if mlast then mgaps[#mgaps + 1] = frame - mlast end
            mlast = frame
        end
        mstate = 0
    end
end)

_G._dr3 = emu.add_machine_frame_notifier(function()
    frame = frame + 1
    if not inplay() then mlast = nil end
    if waitq and frame - waitq.at > 3 then
        if waitq.got then press.queued = press.queued + 1 else
            press[waitq.why] = press[waitq.why] + 1
            if waitq.why == "tile" then tilecodes[waitq.code] = (tilecodes[waitq.code] or 0) + 1 end
        end
        waitq = nil
    end
    -- the drops in flight
    local keep = {}
    for _, d in ipairs(open) do
        if not d.tv and drawn(d.tile) then d.tv = frame end
        local code = sp:read_u8(mapaddr(d.tile))
        if code == T_BOMB or code == T_DUD then d.ok = d.ok or frame end
        if d.ok and d.tv then done[#done + 1] = d
        elseif frame - d.tq > GIVEUP then d.lost = true; done[#done + 1] = d
        else keep[#keep + 1] = d end
    end
    open = keep
end)

local function stats(t)
    if #t == 0 then return "none" end
    table.sort(t)
    local s = 0
    for _, v in ipairs(t) do s = s + v end
    return string.format("n %d mean %.1f median %d p90 %d worst %d", #t, s / #t, t[(#t + 1) // 2],
        t[math.max(1, math.floor(#t * 0.9))], t[#t])
end

_G._dr4 = emu.add_machine_stop_notifier(function()
    local vis, sent, taken, refused, never = {}, {}, 0, 0, 0
    for _, d in ipairs(done) do
        if d.tv then vis[#vis + 1] = d.tv - d.tq else never = never + 1 end
        if d.ts then sent[#sent + 1] = d.ts - d.tq end
        if d.ok then taken = taken + 1 elseif d.lost then refused = refused + 1 end
    end
    local tc = {}
    for k, v in pairs(tilecodes) do tc[#tc + 1] = string.format("%d:%d", k, v) end
    print(string.format("PRESSES %d: queued %d, busy %d, not floor %d (%s), all out %d, throw %d, other %d",
        press.n, press.queued, press.busy, press.tile, table.concat(tc, " "), press.out, press.throw, press.other))
    print(string.format("DROPS %d resolved: taken %d, NOT TAKEN %d, never drawn %d", #done, taken, refused, never))
    print("  press -> drawn (frames): " .. stats(vis))
    print("  press -> A written:      " .. stats(sent))
    print("  M interval in play:      " .. stats(mgaps))
end)
