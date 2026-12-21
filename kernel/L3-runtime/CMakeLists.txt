# Runtime layer (L3): what every running layer above relies on, e.g. panic and kernel output.
list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(Runtime)

add_subdirectory(kio)
