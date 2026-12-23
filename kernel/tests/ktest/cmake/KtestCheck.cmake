#[[
    KtestCheck.cmake - Guards against ktest cases that silently never run

    Two checks, one per level:
      - janus_ktest_check_unbuilt() (configure time): every kernel .c file that
        defines KTEST cases must be registered (see KtestRegistration.cmake),
        otherwise it compiles nowhere. It also runs janus_ktest_check_only_with():
        a library registered with ONLY_WITH must go into at least one image.
      - janus_ktest_verify_kernel() (after each kernel link): every case defined in
        those files must be in the linked image's ktests section. See
        KtestVerifyElf.cmake.

    Test files in <module>/tests/ and <module>/arch/<arch>/tests/ are registered
    automatically, so the configure-time check mainly catches a test file put
    anywhere else: it would compile nowhere, and its cases would never run
    without anything reporting it.

    Files the scan skips on purpose:
      - files below a path component naming another architecture
        (e.g. L5-subsys/drivers/arch/aarch64/tests/ when building x86_64)
      - files below a folder declared with janus_ktest_optional_dir(), for test
        files that only a separate option builds (e.g. the negative control) and
        for code this configuration does not build at all (e.g. the boot
        protocols another architecture uses, declared by L5-subsys/boot)

    The match is textual: a line starting with optional whitespace, then KTEST,
    optional whitespace and "(". A commented-out definition at the start of a line
    of a block comment can still match; that fails loudly and is easy to fix. A
    KTEST hidden behind another macro or an #if is not seen.
]]

include_guard(GLOBAL)

# File listing every registered test source, read at build time by KtestVerifyElf.cmake.
function(_janus_ktest_sources_file OUT)
    set(${OUT} "${CMAKE_BINARY_DIR}/ktest/case_sources.txt" PARENT_SCOPE)
endfunction()

# File listing the cases verified in kernel ELF target ELF_TARGET, one
# "suite.name" per line in registry order. Written by KtestVerifyElf.cmake after
# each link; CTest reads it to register one test per case (KtestTests.cmake).
function(_janus_ktest_cases_file ELF_TARGET OUT)
    set(${OUT} "${CMAKE_BINARY_DIR}/ktest/${ELF_TARGET}.cases" PARENT_SCOPE)
endfunction()

# Declare a folder whose test files are built only by an opt-in option, so the
# unbuilt-file check skips it. Relative paths resolve against the calling
# CMakeLists.txt directory.
function(janus_ktest_optional_dir DIR)
    cmake_path(ABSOLUTE_PATH DIR BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE)
    set_property(GLOBAL APPEND PROPERTY JANUS_KTEST_OPTIONAL_DIRS "${DIR}")
endfunction()

# Fail the configure step if a kernel source defines ktest cases but is not
# registered. Call once, after every module has registered its tests.
function(janus_ktest_check_unbuilt)
    if(NOT JANUS_ENABLE_KTEST)
        return()
    endif()

    set(_kernel_dir "${CMAKE_SOURCE_DIR}/kernel")

    # Every supported architecture except the one being built.
    file(GLOB _arch_dirs LIST_DIRECTORIES true "${_kernel_dir}/cmake/arch/*")
    set(_other_arches "")
    foreach(_dir IN LISTS _arch_dirs)
        if(IS_DIRECTORY "${_dir}")
            cmake_path(GET _dir FILENAME _arch)
            if(NOT _arch STREQUAL JANUS_TARGET_ARCH)
                list(APPEND _other_arches "${_arch}")
            endif()
        endif()
    endforeach()

    get_property(_optional_dirs GLOBAL PROPERTY JANUS_KTEST_OPTIONAL_DIRS)

    # Absolute, normalized paths recorded by janus_ktest_add_cases().
    get_property(_registered GLOBAL PROPERTY JANUS_KTEST_SOURCES)

    # CONFIGURE_DEPENDS re-runs the scan when a .c file is added or removed.
    file(GLOB_RECURSE _candidates CONFIGURE_DEPENDS "${_kernel_dir}/*.c")

    set(_unbuilt "")
    foreach(_file IN LISTS _candidates)
        cmake_path(NORMAL_PATH _file)

        set(_skip FALSE)
        foreach(_arch IN LISTS _other_arches)
            if(_file MATCHES "/${_arch}/")
                set(_skip TRUE)
                break()
            endif()
        endforeach()
        foreach(_dir IN LISTS _optional_dirs)
            cmake_path(IS_PREFIX _dir "${_file}" NORMALIZE _inside)
            if(_inside)
                set(_skip TRUE)
                break()
            endif()
        endforeach()
        if(_skip OR _file IN_LIST _registered)
            continue()
        endif()

        file(STRINGS "${_file}" _hits REGEX "^[ \t]*KTEST[ \t]*\\(" LIMIT_COUNT 1)
        if(_hits)
            cmake_path(RELATIVE_PATH _file BASE_DIRECTORY "${CMAKE_SOURCE_DIR}" OUTPUT_VARIABLE _rel)
            list(APPEND _unbuilt "${_rel}")
        endif()
    endforeach()

    if(_unbuilt)
        list(JOIN _unbuilt "\n  " _listing)
        message(FATAL_ERROR
            "These files define ktest cases but are not built, so their tests would never run:\n"
            "  ${_listing}\n"
            "Move each file into <module>/tests/ (or <module>/arch/<arch>/tests/ for one "
            "architecture), where <module> is a directory that calls janus_add_support(), "
            "janus_add_runtime(), janus_add_service() or janus_add_subsys(); tests there are "
            "built automatically. "
            "Test files outside any module need janus_ktest_add_cases(). If a file is built "
            "only by an opt-in option, put it in a folder declared with janus_ktest_optional_dir().")
    endif()

    janus_ktest_check_only_with()

    # Hand the registered sources to the build-time ELF check.
    list(REMOVE_DUPLICATES _registered)
    list(JOIN _registered "\n" _content)
    _janus_ktest_sources_file(_sources_file)
    file(CONFIGURE OUTPUT "${_sources_file}" CONTENT "${_content}\n" @ONLY)
endfunction()

# Fail the configure step if a test library registered with ONLY_WITH went into
# no kernel image. Every image then excludes its sources, so the post-link check
# would not miss its cases either: they would silently never run. Called by
# janus_ktest_check_unbuilt(), after every image has been created.
function(janus_ktest_check_only_with)
    if(NOT JANUS_ENABLE_KTEST)
        return()
    endif()

    get_property(_targets GLOBAL PROPERTY JANUS_KTEST_TARGETS)
    get_property(_images GLOBAL PROPERTY JANUS_KTEST_IMAGES)

    set(_orphans "")
    foreach(_lib IN LISTS _targets)
        get_target_property(_only_with ${_lib} JANUS_KTEST_ONLY_WITH)
        get_target_property(_linked_into ${_lib} JANUS_KTEST_LINKED_INTO)
        if(_only_with AND NOT _linked_into)
            list(APPEND _orphans "${_lib} (ONLY_WITH ${_only_with})")
        endif()
    endforeach()
    if(NOT _orphans)
        return()
    endif()

    set(_image_listing "")
    foreach(_image IN LISTS _images)
        get_target_property(_deps ${_image} LINK_LIBRARIES)
        list(REMOVE_ITEM _deps ktest_runtime)
        list(JOIN _deps " " _deps_text)
        list(APPEND _image_listing "${_image}: ${_deps_text}")
    endforeach()
    if(NOT _image_listing)
        set(_image_listing "(none)")
    endif()

    list(JOIN _orphans "\n  " _orphan_text)
    list(JOIN _image_listing "\n  " _image_text)
    message(FATAL_ERROR
        "These ktest libraries are linked into no kernel image, so their cases would never run:\n"
        "  ${_orphan_text}\n"
        "ONLY_WITH <target> takes an image only if its janus_add_kernel() DEPENDENCIES name "
        "<target> directly; a target that is only linked through another one does not count. "
        "Direct dependencies of the kernel images:\n"
        "  ${_image_text}\n"
        "Name one of these in ONLY_WITH, or add the target to the image's DEPENDENCIES.")
endfunction()

# Verify after linking that TARGET (a kernel ELF) contains every ktest case
# defined in the registered sources, inside the ktests section. On a mismatch
# the build fails and the ELF is removed. Called by janus_ktest_link_kernel().
#
#   janus_ktest_verify_kernel(<target> [EXCLUDED_SOURCES file.c ...])
#
# EXCLUDED_SOURCES are registered sources deliberately not linked into this
# image (janus_ktest_add_cases(... ONLY_WITH ...)); their cases are not expected.
function(janus_ktest_verify_kernel TARGET)
    if(NOT JANUS_ENABLE_KTEST)
        return()
    endif()
    if(NOT CMAKE_NM)
        message(FATAL_ERROR "JANUS_ENABLE_KTEST=ON needs nm (CMAKE_NM) to verify ${TARGET}.")
    endif()
    cmake_parse_arguments(ARG "" "" "EXCLUDED_SOURCES" ${ARGN})

    _janus_ktest_sources_file(_sources_file)
    _janus_ktest_cases_file(${TARGET} _cases_file)
    # Written even when empty, so a source excluded in an earlier configure is not left behind.
    set(_excluded_file "${CMAKE_BINARY_DIR}/ktest/${TARGET}.excluded")
    list(JOIN ARG_EXCLUDED_SOURCES "\n" _excluded_content)
    file(CONFIGURE OUTPUT "${_excluded_file}" CONTENT "${_excluded_content}\n" @ONLY)

    add_custom_command(TARGET ${TARGET} POST_BUILD
        COMMAND "${CMAKE_COMMAND}"
            -D "NM=${CMAKE_NM}"
            -D "ELF=$<TARGET_FILE:${TARGET}>"
            -D "SOURCES_FILE=${_sources_file}"
            -D "EXCLUDED_FILE=${_excluded_file}"
            -D "SOURCE_ROOT=${CMAKE_SOURCE_DIR}"
            -D "CASES_FILE=${_cases_file}"
            -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/KtestVerifyElf.cmake"
        VERBATIM)
endfunction()
