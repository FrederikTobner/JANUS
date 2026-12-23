-- ktest_log.lua — the serial-output format of a ktest run, shared by
-- run_ktest.lua (writes the log) and check_ktest_case.lua (reads it).
--
-- Kernel side: kernel/tests/ktest/src/ktest.c prints the banner, case and
-- summary lines; kernel/L3-runtime/kio/src/die.c prints the panic banner and ends
-- every panic (CPU exceptions included) with HALT_MARKER.

local M = {}

M.BANNER = "==== ktest ===="

-- A run ends abnormally when one of these appears. kpanic() then prints the
-- reason and finally HALT_MARKER, so readers keep going until that line.
M.CRASH_MARKERS = { "KERNEL PANIC", "CPU EXCEPTION" }
M.HALT_MARKER = "System halted."

-- After the verdict the kernel ends QEMU with one of these exit statuses
-- (kernel/tests/ktest/src/ktest_exit.c): through isa-debug-exit on x86_64 and
-- semihosting on aarch64, added to QEMU's flags by QEMU_KTEST_EXIT_FLAGS.
M.EXIT_PASS = 33
M.EXIT_FAIL = 35

-- First line of the log when run_ktest.lua skipped the boot (no QEMU/firmware).
M.SKIP_PREFIX = "SKIP:"

-- When a run ends without a verdict, run_ktest.lua appends one line of its own
-- that says how QEMU ended, so the case checks need not guess. The kernel never
-- prints this prefix at the start of a line.
M.RUNNER_PREFIX = "ktest-runner: "

-- timeout(1)'s exit status when it had to stop QEMU: 124 after SIGTERM, 137 after
-- the SIGKILL that -k sends when QEMU ignores SIGTERM.
M.TIMEOUT_STATUS = { [124] = true, [137] = true }

--- How QEMU ended a run that has no verdict, from the exit status of timeout(1).
---
--- QEMU runs with -no-reboot, so a guest reset (a triple fault, which never
--- reaches the exception handler) or a shutdown ends it with status 0 and no
--- crash marker in the log.
--- @param status number|nil the exit status, nil if this Lua cannot report it
--- @param timeout string|number the run timeout in seconds
--- @return string the description, e.g. "stopped by the 60 s timeout"
function M.describe_end(status, timeout)
    if status == nil then
        return "QEMU ended before the run finished (this Lua cannot report its exit status)"
    elseif M.TIMEOUT_STATUS[status] then
        return "stopped by the " .. timeout .. " s timeout"
    elseif status == 0 then
        return "QEMU exited with status 0 before the run finished (guest reset or shutdown, e.g. a triple fault)"
    elseif status == M.EXIT_PASS or status == M.EXIT_FAIL then
        return "QEMU exited with status " .. status .. " before the run finished (the ktest exit device was used early)"
    end
    return "QEMU exited with status " .. status .. " before the run finished"
end

--- @return string|nil the description of the runner's line, if line is one
function M.runner_note(line)
    if line:sub(1, #M.RUNNER_PREFIX) == M.RUNNER_PREFIX then
        return line:sub(#M.RUNNER_PREFIX + 1)
    end
    return nil
end

-- Case markers. %S+ stops before a trailing \r from the serial line.
function M.started(line)
    return line:match("%[%s*RUN%s*%]%s+(%S+)")
end

function M.passed(line)
    return line:match("%[%s*OK%s*%]%s+(%S+)")
end

function M.failed(line)
    return line:match("%[%s*FAIL%s*%]%s+(%S+)")
end

--- @return string|nil the crash marker found in line
function M.crash(line)
    for _, marker in ipairs(M.CRASH_MARKERS) do
        if line:find(marker, 1, true) then
            return marker
        end
    end
    return nil
end

function M.halted(line)
    return line:find(M.HALT_MARKER, 1, true) ~= nil
end

--- @return number|nil, number|nil, number|nil run, passed and failed counts
function M.summary(line)
    local run, passed, failed = line:match("KTEST SUMMARY:%s*(%d+)%s+run,%s*(%d+)%s+passed,%s*(%d+)%s+failed")
    if run then
        return tonumber(run), tonumber(passed), tonumber(failed)
    end
    return nil
end

--- The final verdict line ("KTEST: PASS" or "KTEST: FAIL ..."); the kernel halts after it.
function M.verdict(line)
    return line:match("KTEST:%s+(%u+)")
end

return M
