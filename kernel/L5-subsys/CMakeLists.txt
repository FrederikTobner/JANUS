list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(Subsystem)

add_subdirectory(boot)
add_subdirectory(drivers)
add_subdirectory(interrupts)
add_subdirectory(mm)
