#[[
    KtestVerifyElf.cmake - Build-time check that a linked kernel contains every ktest case

    Run with `cmake -P` as a POST_BUILD step of each kernel ELF (see
    janus_ktest_verify_kernel() in KtestCheck.cmake). The configure-time check
    proves that every test *file* is compiled; this one proves that every test
    *case* defined in those files reached the registry of the linked image.

    Expected cases: every `KTEST(suite, name)` line in the registered test
    sources, read now (not at configure time) so edits to a test file are seen.
    Actual cases: the `ktest_case_<suite>__<name>` symbols in the ELF, each of
    which must lie inside [__start_ktests, __stop_ktests).

    Errors fail the build and remove the ELF, so no ISO is built from it:
      - a KTEST line that cannot be parsed, uses "__" in a name, or repeats a pair
      - a case defined in source but missing from the image (e.g. hidden by #if)
      - a case in the image but outside the ktests section
      - a case in the image that no KTEST line defines (e.g. a wrapper macro)

    Inputs (-D): NM, ELF, SOURCES_FILE (one absolute path per line), SOURCE_ROOT.
    Optional: EXCLUDED_FILE, the sources deliberately not linked into this image
    (same format); their cases are not expected. CASES_FILE: on success the
    verified cases are written there, one "suite.name" per line in registry
    order, for the per-case CTest tests (KtestTests.cmake). On failure it is
    removed together with the ELF.
]]

# Script mode does not inherit the project's policies: without this, CMake 3.x
# runs the script with every policy set to OLD (e.g. no if(IN_LIST)).
cmake_minimum_required(VERSION 3.20)

foreach(_var IN ITEMS NM ELF SOURCES_FILE SOURCE_ROOT)
    if(NOT DEFINED ${_var} OR "${${_var}}" STREQUAL "")
        message(FATAL_ERROR "KtestVerifyElf.cmake: -D ${_var}=... is required")
    endif()
endforeach()

cmake_path(GET ELF FILENAME _elf_name)
set(_errors "")

# Fail the build and remove the image, so a stale binary cannot be packed.
function(_ktest_fail)
    list(JOIN _errors "\n  " _listing)
    file(REMOVE "${ELF}")
    if(CASES_FILE)
        file(REMOVE "${CASES_FILE}")
    endif()
    message(FATAL_ERROR
        "ktest: ${_elf_name} does not match the registered test sources:\n"
        "  ${_listing}\n"
        "The kernel image was removed. Write each test as KTEST(suite, name) on one line, "
        "without #if around it or a macro wrapping it, and with no \"__\" in suite or name "
        "(see kernel/tests/ktest/README.md).")
endfunction()

# nm prints addresses zero-padded to a fixed width per file, but normalize anyway
# so string comparison orders addresses correctly (they do not fit math(EXPR)).
function(_ktest_norm_addr IN OUT)
    string(TOLOWER "${IN}" _addr)
    string(LENGTH "${_addr}" _len)
    while(_len LESS 16)
        string(PREPEND _addr "0")
        math(EXPR _len "${_len} + 1")
    endwhile()
    set(${OUT} "${_addr}" PARENT_SCOPE)
endfunction()

# --- Expected cases, from the sources --------------------------------------
# The prefix must match the one in janus_ktest_check_unbuilt() (KtestCheck.cmake).
set(_def_prefix "^[ \t]*KTEST[ \t]*\\(")
set(_def_full "^[ \t]*KTEST[ \t]*\\([ \t]*([A-Za-z_][A-Za-z0-9_]*)[ \t]*,[ \t]*([A-Za-z_][A-Za-z0-9_]*)[ \t]*\\)")

file(STRINGS "${SOURCES_FILE}" _sources)
# Sources deliberately not linked into this image (janus_ktest_add_cases(ONLY_WITH)).
set(_excluded "")
if(EXCLUDED_FILE AND EXISTS "${EXCLUDED_FILE}")
    file(STRINGS "${EXCLUDED_FILE}" _excluded)
endif()
set(_expected "")        # keys "<suite>__<name>"
set(_expected_files "")  # parallel list: source file of each key
foreach(_src IN LISTS _sources)
    if(_src IN_LIST _excluded)
        continue()
    endif()
    cmake_path(RELATIVE_PATH _src BASE_DIRECTORY "${SOURCE_ROOT}" OUTPUT_VARIABLE _rel)
    if(NOT EXISTS "${_src}")
        list(APPEND _errors "registered test source does not exist: ${_rel}")
        continue()
    endif()
    file(STRINGS "${_src}" _lines REGEX "${_def_prefix}")
    foreach(_line IN LISTS _lines)
        string(STRIP "${_line}" _shown)
        if(NOT _line MATCHES "${_def_full}")
            list(APPEND _errors "${_rel}: cannot read suite and name from: ${_shown}")
            continue()
        endif()
        set(_suite "${CMAKE_MATCH_1}")
        set(_name "${CMAKE_MATCH_2}")
        if(_suite MATCHES "__" OR _name MATCHES "__")
            list(APPEND _errors "${_rel}: suite and name must not contain \"__\": ${_shown}")
            continue()
        endif()
        set(_key "${_suite}__${_name}")
        list(FIND _expected "${_key}" _dup)
        if(NOT _dup EQUAL -1)
            list(GET _expected_files ${_dup} _first)
            list(APPEND _errors "${_suite}.${_name} is defined twice: ${_first} and ${_rel}")
            continue()
        endif()
        list(APPEND _expected "${_key}")
        list(APPEND _expected_files "${_rel}")
    endforeach()
endforeach()

# --- Actual cases, from the ELF --------------------------------------------
execute_process(
    COMMAND "${NM}" "${ELF}"
    OUTPUT_VARIABLE _nm_out
    ERROR_VARIABLE _nm_err
    RESULT_VARIABLE _nm_rc)
if(NOT _nm_rc EQUAL 0)
    list(APPEND _errors "${NM} failed on ${_elf_name}: ${_nm_err}")
    _ktest_fail()
endif()

set(_start "")
set(_stop "")
set(_actual "")
set(_actual_addrs "")
string(REPLACE "\n" ";" _nm_lines "${_nm_out}")
foreach(_line IN LISTS _nm_lines)
    if(NOT _line MATCHES "^([0-9a-fA-F]+) [A-Za-z] (.+)$")
        continue()
    endif()
    set(_addr "${CMAKE_MATCH_1}")
    set(_sym "${CMAKE_MATCH_2}")
    if(_sym STREQUAL "__start_ktests")
        _ktest_norm_addr("${_addr}" _start)
    elseif(_sym STREQUAL "__stop_ktests")
        _ktest_norm_addr("${_addr}" _stop)
    elseif(_sym MATCHES "^ktest_case_(.+)$")
        list(APPEND _actual "${CMAKE_MATCH_1}")
        _ktest_norm_addr("${_addr}" _norm)
        list(APPEND _actual_addrs "${_norm}")
    endif()
endforeach()

if(_start STREQUAL "" OR _stop STREQUAL "")
    list(APPEND _errors "${_elf_name} has no __start_ktests/__stop_ktests symbols (linker script?)")
    _ktest_fail()
endif()

# Turn "<suite>__<name>" into "suite.name" for messages.
function(_ktest_display KEY OUT)
    string(FIND "${KEY}" "__" _pos)
    string(SUBSTRING "${KEY}" 0 ${_pos} _suite)
    math(EXPR _pos "${_pos} + 2")
    string(SUBSTRING "${KEY}" ${_pos} -1 _name)
    set(${OUT} "${_suite}.${_name}" PARENT_SCOPE)
endfunction()

# --- Compare ---------------------------------------------------------------
foreach(_key _file IN ZIP_LISTS _expected _expected_files)
    if(NOT _key IN_LIST _actual)
        _ktest_display("${_key}" _shown)
        list(APPEND _errors "${_shown} is defined in ${_file} but missing from ${_elf_name}")
    endif()
endforeach()

foreach(_key _addr IN ZIP_LISTS _actual _actual_addrs)
    _ktest_display("${_key}" _shown)
    if(NOT _key IN_LIST _expected)
        list(APPEND _errors "${_shown} is in ${_elf_name} but no KTEST(...) line in a registered source defines it")
    endif()
    if(_addr STRLESS _start OR NOT _addr STRLESS _stop)
        list(APPEND _errors "${_shown} is in ${_elf_name} but outside the ktests section, so it never runs")
    endif()
endforeach()

if(_errors)
    _ktest_fail()
endif()

list(LENGTH _expected _count)
message(STATUS "ktest: ${_elf_name} contains all ${_count} registered cases")

# Hand the verified case list to CTest, in the order the kernel runs them
# (ascending descriptor address, i.e. registry order).
if(CASES_FILE)
    set(_ordered "")
    foreach(_key _addr IN ZIP_LISTS _actual _actual_addrs)
        _ktest_display("${_key}" _shown)
        list(APPEND _ordered "${_addr} ${_shown}")
    endforeach()
    list(SORT _ordered)
    set(_content "")
    foreach(_entry IN LISTS _ordered)
        string(REGEX REPLACE "^[0-9a-f]+ " "" _shown "${_entry}")
        string(APPEND _content "${_shown}\n")
    endforeach()
    file(WRITE "${CASES_FILE}" "${_content}")
endif()
