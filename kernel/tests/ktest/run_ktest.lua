#!/usr/bin/env lua
-- run_ktest.lua — boot a ktest kernel once and record its serial log.
--
-- The kernel runs every KTEST case in a single boot. This runner is the CTest
-- test ktest_boot_<proto>: it boots the ISO in QEMU headless and writes the
-- serial output to --log. Each case is then judged from that log by its own
-- CTest test (check_ktest_case.lua), so a failing, crashing or hanging case
-- fails that case's test, not this one. This runner fails only when the run
-- produced no usable results: CTest marks every case test "Not Run" when it
-- fails, so failing for a single case would hide which case it was.
--
-- After the verdict line the kernel ends QEMU itself (ktest_exit.c), so the
-- runner reads until QEMU exits and checks that the exit status matches the
-- verdict (ktest_log.EXIT_PASS / EXIT_FAIL). A mismatch, or a QEMU that only
-- stops at the timeout, fails the run: the exit path is broken.
--
-- When QEMU ends without a verdict (a guest reset, a hang stopped by the
-- timeout), the runner appends a line with ktest_log.RUNNER_PREFIX that says
-- which, so the case tests report the real cause.
--
-- Exit codes: 0 usable results, 1 broken run, 2 usage, 77 skipped (no QEMU or
-- firmware). When skipped, the log holds only the SKIP line, so the case tests,
-- which CTest still runs after a skipped fixture, report skipped too.

local RC_PASS, RC_FAIL, RC_SKIP, RC_USAGE = 0, 1, 77, 2

local function script_dir()
    local src = arg and arg[0] or ""
    return src:match("^(.*)[/\\][^/\\]*$") or "."
end

package.path = script_dir() .. "/?.lua;" .. package.path
local ktest_log = require("ktest_log")

local function shq(str)
    return "'" .. tostring(str):gsub("'", "'\\''") .. "'"
end

local function ok_exit(a, _, code)
    if type(a) == "boolean" then
        return a
    end
    return a == 0 or code == 0
end

local function command_exists(cmd)
    return ok_exit(os.execute("command -v " .. shq(cmd) .. " >/dev/null 2>&1"))
end

local function file_exists(path)
    if not path or #path == 0 then
        return false
    end
    local f = io.open(path, "r")
    if f then
        f:close()
        return true
    end
    return false
end

local function kill_pidfile(pidfile)
    local f = io.open(pidfile, "r")
    if not f then
        return
    end
    local pid = f:read("*n")
    f:close()
    if pid then
        os.execute("kill " .. math.floor(pid) .. " >/dev/null 2>&1")
    end
    os.remove(pidfile)
end

local function usage(msg)
    if msg then
        io.stderr:write("run_ktest.lua: ", msg, "\n")
    end
    io.stderr:write(
        "usage: lua run_ktest.lua --qemu <bin> --iso <path> --log <path>\n",
        "                        [--machine \"<flags>\"] [--bios <path>] [--require-bios]\n",
        "                        [--timeout <seconds>] [--memory <size>]\n"
    )
    os.exit(RC_USAGE)
end

local function parse_args(argv)
    local a = { machine = "", timeout = "60", memory = "256M" }
    local i = 1
    while argv[i] do
        local key = argv[i]
        local val = argv[i + 1]
        local step = 2

        if key == "--require-bios" then
            -- Flag without a value: the machine boots nothing without firmware.
            a.require_bios = true
            val, step = true, 1
        elseif key == "--qemu" then
            a.qemu = val
        elseif key == "--iso" then
            a.iso = val
        elseif key == "--log" then
            a.log = val
        elseif key == "--machine" then
            a.machine = val
        elseif key == "--bios" then
            a.bios = val
        elseif key == "--timeout" then
            a.timeout = val
        elseif key == "--memory" then
            a.memory = val
        else
            usage("unknown argument: " .. tostring(key))
        end

        if val == nil then
            usage("missing value for " .. tostring(key))
        end
        i = i + step
    end

    for _, required in ipairs({ "qemu", "iso", "log" }) do
        if not a[required] then
            usage("--" .. required .. " is required")
        end
    end
    return a
end

local function build_command(a, pidfile)
    local parts = {
        "timeout", "-k", "5", tostring(a.timeout),
        shq(a.qemu),
        a.machine,
        "-cdrom", shq(a.iso),
        "-boot", "d",
        "-m", a.memory,
        "-serial", "file:/dev/stdout",
        "-display", "none",
        "-monitor", "none",
        -- No -no-shutdown: since QEMU 9, isa-debug-exit ends the run as a guest
        -- shutdown with an exit code, which -no-shutdown would turn into a pause.
        "-no-reboot",
        "-L", "pc-bios",
        "-pidfile", shq(pidfile),
    }

    if a.bios and #a.bios > 0 then
        parts[#parts + 1] = "-bios"
        parts[#parts + 1] = shq(a.bios)
    end

    return table.concat(parts, " ") .. " 2>&1"
end

--- Exit status of the shell command, from the results of pipe:close().
--- @return number|nil the status (128 + signal for a signal), nil if Lua 5.1
--- or LuaJIT cannot report it
local function exit_status(_, how, code)
    if how == "exit" then
        return code
    elseif how == "signal" then
        return 128 + code
    end
    return nil
end

--- " (QEMU exited with status N)" or " (timed out)" to append to a failure, or "".
local function status_note(status)
    if status == nil then
        return ""
    elseif ktest_log.TIMEOUT_STATUS[status] then
        return " (timed out)"
    end
    return " (QEMU exited with status " .. status .. ")"
end

--- Boot once, write the log, and decide whether the run produced usable results.
--- @return number exit code, string message, table|nil captured serial lines
local function run(a)
    if not command_exists(a.qemu) then
        return RC_SKIP, "SKIP: QEMU not available (" .. a.qemu .. ")"
    end
    if a.bios and #a.bios > 0 and not file_exists(a.bios) then
        return RC_SKIP, "SKIP: firmware not found (" .. a.bios .. ")"
    end
    if a.require_bios and not (a.bios and #a.bios > 0) then
        return RC_SKIP, "SKIP: this machine needs UEFI firmware but none was found "
            .. "(set it with -D AARCH64_UEFI_FIRMWARE=<path>)"
    end

    local logf = io.open(a.log, "w")
    if not logf then
        return RC_FAIL, "FAIL: cannot write " .. a.log
    end
    local pidfile = os.tmpname()
    local command = build_command(a, pidfile)
    logf:write("command: ", command, "\n")
    logf:flush()

    local pipe = io.popen(command, "r")
    if not pipe then
        logf:close()
        return RC_FAIL, "FAIL: could not launch QEMU"
    end

    local captured = {}
    local saw_banner = false
    local cases_started = 0
    local active_case = nil -- started but not finished
    local crash = nil -- crash marker seen
    local summary_run, summary_pass, summary_fail = nil, nil, nil
    local verdict = nil -- "PASS" or "FAIL" from the final verdict line

    for line in pipe:lines() do
        captured[#captured + 1] = line
        logf:write(line, "\n")

        if crash then
            -- Keep the panic reason in the log; the kernel prints the halt
            -- marker last and then never prints again.
            if ktest_log.halted(line) then
                break
            end
        else
            crash = ktest_log.crash(line)
            if line:find(ktest_log.BANNER, 1, true) then
                saw_banner = true
            end
            local started = ktest_log.started(line)
            if started then
                cases_started = cases_started + 1
                active_case = started
            end
            if ktest_log.passed(line) or ktest_log.failed(line) then
                active_case = nil
            end
            local run_n, pass_n, fail_n = ktest_log.summary(line)
            if run_n then
                summary_run, summary_pass, summary_fail = run_n, pass_n, fail_n
            end
            -- No break on the verdict: the kernel now ends QEMU itself, and its
            -- exit status is checked against the verdict below.
            verdict = verdict or ktest_log.verdict(line)
        end
    end

    local status = nil
    if crash then
        -- A panic halts the kernel without ending QEMU: stop it here.
        kill_pidfile(pidfile)
        logf:close()
        pipe:close()
    else
        -- EOF: QEMU exited on its own, or timeout(1) stopped it (and waited for it).
        status = exit_status(pipe:close())
        os.remove(pidfile)
        -- Without a verdict, say in the log how the run ended: the log alone
        -- cannot tell a guest reset (no crash marker) from a hang.
        if not verdict then
            local note = ktest_log.RUNNER_PREFIX .. ktest_log.describe_end(status, a.timeout)
            logf:write(note, "\n")
            captured[#captured + 1] = note
        end
        logf:close()
    end

    if not saw_banner then
        local why = crash and (" (" .. crash .. " before the ktest run)") or status_note(status)
        return RC_FAIL, "FAIL: ktest banner was not seen" .. why, captured
    end
    if crash then
        if active_case then
            return RC_PASS, crash .. " while running " .. active_case
                .. "; reported by that case's test", captured
        end
        if verdict then
            return RC_FAIL, "FAIL: " .. crash .. " after the verdict line: ktest_exit() could not end "
                .. "QEMU (on aarch64, QEMU was started without -semihosting-config; see "
                .. "QEMU_KTEST_EXIT_FLAGS)", captured
        end
        return RC_FAIL, "FAIL: " .. crash .. " outside any test case", captured
    end
    if not summary_run then
        if active_case then
            return RC_PASS, active_case .. " did not finish: " .. ktest_log.describe_end(status, a.timeout)
                .. "; reported by that case's test", captured
        end
        return RC_FAIL, "FAIL: ktest summary was not reported" .. status_note(status), captured
    end
    if summary_run <= 0 then
        return RC_FAIL, "FAIL: no ktest case is registered", captured
    end
    if summary_pass + summary_fail ~= summary_run or cases_started ~= summary_run then
        return RC_FAIL, string.format(
            "FAIL: inconsistent summary (%d run, %d passed, %d failed; %d cases started)",
            summary_run, summary_pass, summary_fail, cases_started), captured
    end
    if not verdict then
        return RC_FAIL, "FAIL: no verdict line after the summary" .. status_note(status), captured
    end
    if (verdict == "PASS") ~= (summary_fail == 0) then
        return RC_FAIL, string.format("FAIL: verdict KTEST: %s contradicts the summary (%d failed)",
            verdict, summary_fail), captured
    end

    -- The kernel must end QEMU with the status that matches its verdict.
    local expected = verdict == "PASS" and ktest_log.EXIT_PASS or ktest_log.EXIT_FAIL
    local exit_note
    if status == nil then
        exit_note = "QEMU exit status not checked: this Lua cannot report it"
    elseif ktest_log.TIMEOUT_STATUS[status] then
        return RC_FAIL, "FAIL: the kernel printed its verdict, but QEMU did not exit until the timeout. "
            .. "Was QEMU started without the ktest exit device (QEMU_KTEST_EXIT_FLAGS)?", captured
    elseif status ~= expected then
        return RC_FAIL, string.format("FAIL: QEMU exited with status %d, but verdict KTEST: %s should "
            .. "give %d", status, verdict, expected), captured
    else
        exit_note = string.format("QEMU exit status %d", status)
    end

    return RC_PASS, string.format(
        "run completed: %d run, %d passed, %d failed, %s (each case is reported by its own test)",
        summary_run, summary_pass, summary_fail, exit_note), captured
end

local a = parse_args(arg)
-- Never leave an old log behind for the case tests to read.
os.remove(a.log)
local code, msg, captured = run(a)
if code == RC_SKIP then
    local logf = io.open(a.log, "w")
    if logf then
        logf:write(msg, "\n")
        logf:close()
    end
end

io.stderr:write(msg, "\n")
if code == RC_FAIL and captured and #captured > 0 then
    io.stderr:write("--- ktest serial output ---\n")
    for _, line in ipairs(captured) do
        io.stderr:write(line, "\n")
    end
    io.stderr:write("--- end serial output ---\n")
end
os.exit(code)
