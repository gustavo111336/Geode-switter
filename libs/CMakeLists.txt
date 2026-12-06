add_library(external_libs INTERFACE)

if (WIN32)
    target_link_libraries(external_libs INTERFACE opengl32)
endif()
