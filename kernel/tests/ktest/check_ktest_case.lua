#!/usr/bin/env lua
-- check_ktest_case.lua — judge one ktest case from the serial log of a ktest run.
--
-- The kernel runs every case in a single boot. run_ktest.lua boots it once and
-- writes the serial log (CTest test ktest_boot_<proto>, the fixture setup); this
-- script is the CTest test of one case: it prints the case's lines from that
-- log and exits with the case's verdict.
--
--   PASS  "[  OK  ] suite.name"
--   FAIL  "[ FAIL ] suite.name"; the run crashed or ended while the case
--         was running; or the case was never reached
--   SKIP  the boot was skipped (no QEMU or firmware), so there is no result
--
-- With --expect-fail the case must report "[ FAIL ]" (negative control); any
-- other outcome, including a crash or not being reached, fails.

local RC_PASS, RC_FAIL, RC_SKIP, RC_USAGE = 0, 1, 77, 2

local function script_dir()
    local src = arg and arg[0] or ""
    return src:match("^(.*)[/\\][^/\\]*$") or "."
end

package.path = script_dir() .. "/?.lua;" .. package.path
local ktest_log = require("ktest_log")

local function usage(msg)
    if msg then
        io.stderr:write("check_ktest_case.lua: ", msg, "\n")
    end
    io.stderr:write("usage: lua check_ktest_case.lua --log <path> --case <suite.name> [--expect-fail]\n")
    os.exit(RC_USAGE)
end

local function parse_args(argv)
    local a = {}
    local i = 1
    while argv[i] do
        local key, val, step = argv[i], argv[i + 1], 2
        if key == "--expect-fail" then
            a.expect_fail = true
            val, step = true, 1
        elseif key == "--log" then
            a.log = val
        elseif key == "--case" then
            a.case = val
        else
            usage("unknown argument: " .. tostring(key))
        end
        if val == nil then
            usage("missing value for " .. tostring(key))
        end
        i = i + step
    end
    if not a.log then
        usage("--log is required")
    end
    if not a.case then
        usage("--case is required")
    end
    return a
end

local function read_lines(path)
    local f = io.open(path, "r")
    if not f then
        return nil
    end
    local lines = {}
    for line in f:lines() do
        lines[#lines + 1] = line
    end
    f:close()
    return lines
end

--- How a run that ended inside a case ended, judged from the lines after its start:
--- a crash marker, or the line run_ktest.lua appends when QEMU ended without a
--- verdict (a guest reset, the timeout).
local function how_it_ended(lines, from)
    for i = from, #lines do
        local crash = ktest_log.crash(lines[i])
        if crash then
            return "crashed (" .. crash .. ")"
        end
        local note = ktest_log.runner_note(lines[i])
        if note then
            return "did not finish: " .. note
        end
    end
    return "did not finish (the serial log ends inside it)"
end

--- @return number exit code, string message, table|nil the case's log lines
local function check(a)
    local lines = read_lines(a.log)
    if not lines then
        return RC_FAIL, "FAIL: no serial log at " .. a.log .. " (did ktest_boot run?)"
    end
    if lines[1] and lines[1]:sub(1, #ktest_log.SKIP_PREFIX) == ktest_log.SKIP_PREFIX then
        return RC_SKIP, lines[1]
    end

    -- Find the case, and the case the run ended in, if it did not finish.
    local first, last, verdict = nil, nil, nil
    local unfinished, unfinished_at = nil, nil
    for i, line in ipairs(lines) do
        local started = ktest_log.started(line)
        if started then
            unfinished, unfinished_at = started, i
            if started == a.case then
                first = i
            end
        end
        local done = ktest_log.passed(line) or ktest_log.failed(line)
        if done then
            unfinished = nil
            if first and not last and done == a.case then
                last = i
                verdict = ktest_log.passed(line) and "ok" or "fail"
            end
        end
    end

    if not first then
        if unfinished then
            return RC_FAIL, "FAIL: " .. a.case .. " was not reached: " .. unfinished
                .. " " .. how_it_ended(lines, unfinished_at)
        end
        return RC_FAIL, "FAIL: " .. a.case .. " is not in the serial log (stale build or wrong image?)"
    end

    local slice = {}
    for i = first, last or #lines do
        slice[#slice + 1] = lines[i]
    end

    if not verdict then
        return RC_FAIL, "FAIL: " .. a.case .. " " .. how_it_ended(lines, first), slice
    end
    if a.expect_fail then
        if verdict == "fail" then
            return RC_PASS, "PASS: " .. a.case .. " failed as expected", slice
        end
        return RC_FAIL, "FAIL: " .. a.case .. " passed but is expected to fail", slice
    end
    if verdict == "fail" then
        return RC_FAIL, "FAIL: " .. a.case, slice
    end
    return RC_PASS, "PASS: " .. a.case, slice
end

local a = parse_args(arg)
local code, msg, slice = check(a)
if slice then
    for _, line in ipairs(slice) do
        io.stdout:write(line, "\n")
    end
end
io.stdout:write(msg, "\n")
os.exit(code)
