# Services layer (L4): shared facilities for subsystems, e.g. the kernel heap.
list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(Service)

add_subdirectory(kmalloc)
