-- shots.lua -- runs the card's zxtext.lua (the scenario's steps) and, as well:
--   * a MAME snapshot every ZX_SNAP_EVERY emulated seconds (default 2) into the
--     snapshot directory, named in the log with its time (ZX_SNAP_FROM and
--     ZX_SNAP_UNTIL bound them): 5 Card Stud's support/zxspectrum/shots.lua;
--   * the guard: with ZX_GUARD=HEX (the program's zx_frames), each frame checks
--     the engine's interrupt ran exactly once since the last ("GUARD" lines:
--     frames seen, frames where it didn't).
-- ZX_TEXT_LUA is zxtext.lua's path. MAME runs an autoboot script again at
-- every soft reset (the card resets the Spectrum into the tape): what is
-- already running goes on.
if SHOTS_FRAME == nil then
    dofile(os.getenv("ZX_TEXT_LUA"))

    local machine = manager.machine
    local every = tonumber(os.getenv("ZX_SNAP_EVERY") or "2")
    local from = tonumber(os.getenv("ZX_SNAP_FROM") or "0")
    local untilsecs = tonumber(os.getenv("ZX_SNAP_UNTIL") or "1e9")
    local guard = os.getenv("ZX_GUARD")
    local gaddr = guard and tonumber(guard, 16)
    local next_at = math.max(every, from)
    local count = 0
    local last, seen, missed, run = nil, 0, 0, 0

    SHOTS_FRAME = emu.add_machine_frame_notifier(function()
        local now = machine.time:as_double()
        if gaddr then
            local space = machine.devices[":maincpu"].spaces["program"]
            local v = space:read_u8(gaddr)
            -- armed once it has counted one a frame for 3 frames (the program
            -- has started the engine: before, the byte is anything)
            if last ~= nil then
                local step = v == (last + 1) % 256
                if run >= 3 then
                    seen = seen + 1
                    if not step then
                        missed = missed + 1
                        if missed <= 12 and os.getenv("ZX_GUARD_LOG") then
                            print(string.format("MISS at %.3f s: %d after %d", now, v, last))
                        end
                    end
                elseif step then
                    run = run + 1
                else
                    run = 0
                end
            end
            last = v
        end
        if now >= next_at and now <= untilsecs then
            next_at = now + every
            count = count + 1
            machine.video:snapshot()
            print(string.format("SNAP %d at %.2f s", count, now))
            if gaddr then print(string.format("GUARD %d frames, %d missed", seen, missed)) end
        end
    end)
end
